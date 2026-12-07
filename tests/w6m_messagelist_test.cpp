// VERIFIES 0x5D39D0 (MessageListClass::MessageListClass)
// VERIFIES 0x5D3A40 (MessageListClass::~MessageListClass)
// VERIFIES 0x5D3A60 (MessageListClass::Init)
// VERIFIES 0x5D3F60 (MessageListClass::GetMessage)
// VERIFIES 0x5D3F90 (MessageListClass::GetLabel)
// VERIFIES 0x5D41E0 (MessageListClass::SetEditFocus)
// VERIFIES 0x5D41F0 (MessageListClass::HasEditFocus)
// VERIFIES 0x5D4400 (MessageListClass::GetEditBuffer)
// VERIFIES 0x5D4410 (MessageListClass::SetEditColor)
// VERIFIES 0x5D4430 (MessageListClass::Manage)
// VERIFIES 0x5D4AA0 (MessageListClass::NumMessages)
// VERIFIES 0x5D4AD0 (MessageListClass::SetWidth)
// VERIFIES 0x5D4B20 (MessageListClass::TrimMessage)
// VERIFIES 0x5D4BF0 (MessageListClass::ComputeY)
// Expected values by hand from the disassembly: the caps of Init, the
// deadline comparison of Manage (strictly later than the deadline), the
// cut positions of TrimMessage counted on the test texts.
#include "messagelist/messagelistclass.h"

#include "runtime/fixes.h"
#include "ui/gadgetclass.h"
#include "ui/textlabelclass.h"

#include <cstdint>
#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int destroyed = 0;

// A label that says when it is deleted.
struct Label : TextLabelClass
{
	Label(WideChar * text, int id, int deadline) : TextLabelClass(text, 0, 0, 0, 0)
	{
		UserData1 = reinterpret_cast<void *>(static_cast<std::intptr_t>(deadline));
		UserData2 = reinterpret_cast<void *>(static_cast<std::intptr_t>(id));
	}
	~Label() override { ++destroyed; }
};

// Appends a new line to the list.
Label * Append(MessageListClass & list, WideChar * text, int id, int deadline)
{
	Label * const label = new Label(text, id, deadline);
	if (list.MessageList == nullptr) {
		list.MessageList = label;
	} else {
		label->AddTail(*list.MessageList);
	}
	return label;
}

bool WideEquals(WideChar const * a, WideChar const * b)
{
	for (;; ++a, ++b) {
		if (*a != *b) {
			return false;
		}
		if (*a == 0) {
			return true;
		}
	}
}

void Copy(WideChar * dest, WideChar const * source)
{
	while ((*dest++ = *source++) != 0) {
	}
}

bool AllFree(MessageListClass const & list)
{
	for (WideChar available : list.BufferAvail) {
		if (available != 1) {
			return false;
		}
	}
	return true;
}

WideChar scratch[8] = u"text";

void Construction()
{
	Check("the static instance starts empty", MessageListClass::Instance.MessageList == nullptr
		&& AllFree(MessageListClass::Instance) && MessageListClass::Instance.EditBuffer[0] == 0);

	MessageListClass list;
	Check("constructor: no lines, no typed line", list.MessageList == nullptr && list.EditLabel == nullptr
		&& !list.IsEdit && !list.AdjustEdit && !list.EnableOverflow);
	Check("constructor: zero geometry", list.MessagePos.X == 0 && list.MessagePos.Y == 0 && list.MaxMessageCount == 0
		&& list.MaxCharacters == 0 && list.Height == 0 && list.EditPos.X == 0 && list.EditPos.Y == 0 && list.Width == 0);
	Check("constructor: empty texts", list.EditBuffer[0] == 0 && list.OverflowBuffer[0] == 0
		&& list.EditCurrentPos == 0 && list.EditInitialPos == 0 && list.CursorCharacter == 0
		&& list.OverflowStart == 0 && list.OverflowEnd == 0);
	Check("constructor: all fourteen buffers free", AllFree(list));
}

void Init()
{
	MessageListClass list;

	// Caps: 14 lines, 112 characters; the height argument is not read.
	list.Init(10, 20, 20, 200, 99, -1, 5, 0x101, 50, 300, 640);
	Check("init: the width less 8", list.Width == 632);
	Check("init: the position", list.MessagePos.X == 10 && list.MessagePos.Y == 20);
	Check("init: at most 14 lines", list.MaxMessageCount == 14);
	Check("init: at most 112 characters", list.MaxCharacters == 0x70);
	Check("init: a line is 19 high whatever is asked", list.Height == 19);
	Check("init: overflow on (low byte 1)", list.EnableOverflow);
	Check("init: an edit position of -1 puts the typed line on top", list.AdjustEdit && list.EditPos.X == 10
		&& list.EditPos.Y == 20 && !list.IsEdit);
	// The end is pulled below the line length: 111; the start (50) is
	// below it already.
	Check("init: the overflow end inside the line", list.OverflowEnd == 111 && list.OverflowStart == 50);

	list.Init(1, 2, 3, 40, 0, 7, 8, 0x100, 60, 45, 100);
	Check("init: small values are kept", list.Width == 92 && list.MaxMessageCount == 3 && list.MaxCharacters == 40
		&& list.MessagePos.X == 1 && list.MessagePos.Y == 2);
	Check("init: only the low byte of the overflow switch", !list.EnableOverflow);
	Check("init: an edit position of its own", !list.AdjustEdit && list.EditPos.X == 7 && list.EditPos.Y == 8);
	// End 45 is not below 40: 39. Start 60 is not below 39: 38.
	Check("init: the overflow start below the end", list.OverflowEnd == 39 && list.OverflowStart == 38);

	list.Init(1, 2, 3, 40, 0, 7, -1, 0, 30, 30, 100);
	Check("init: -1 in Y alone is enough", list.AdjustEdit && list.EditPos.X == 1 && list.EditPos.Y == 2);
	Check("init: an equal start moves down", list.OverflowEnd == 30 && list.OverflowStart == 29);

	// Every line is deleted and every buffer freed.
	Append(list, list.MessageBuffers[0], 1, 0);
	Append(list, list.MessageBuffers[1], 2, 0);
	Append(list, list.MessageBuffers[2], 3, 0);
	list.BufferAvail[0] = 0;
	list.BufferAvail[1] = 0;
	list.BufferAvail[2] = 0;
	list.EditBuffer[0] = u'x';
	list.OverflowBuffer[0] = u'y';
	list.EditCurrentPos = 4;
	list.EditInitialPos = 2;
	list.CursorCharacter = u'_';
	// A typed line is deleted too.
	list.IsEdit = true;
	list.EditLabel = new Label(scratch, 0, 0);
	destroyed = 0;
	list.Init(0, 0, 5, 50, 0, 0, 0, 0, 10, 20, 640);
	Check("init: three lines and the typed line deleted", destroyed == 4 && list.MessageList == nullptr
		&& list.EditLabel == nullptr && !list.IsEdit);
	Check("init: the buffers are free again", AllFree(list));
	Check("init: the typed text is emptied", list.EditBuffer[0] == 0 && list.OverflowBuffer[0] == 0
		&& list.EditCurrentPos == 0 && list.EditInitialPos == 0 && list.CursorCharacter == 0);

	// Quirk: a label left in EditLabel while nothing is typed is dropped
	// without being deleted.
	Label * const stray = new Label(scratch, 0, 0);
	list.EditLabel = stray;
	destroyed = 0;
	list.Init(0, 0, 5, 50, 0, 0, 0, 0, 10, 20, 640);
	Check("init: a stray edit label is forgotten, not deleted", destroyed == 0 && list.EditLabel == nullptr);
	delete stray;
}

void Destruction()
{
	destroyed = 0;
	{
		MessageListClass list;
		list.Init(0, 0, 5, 50, 0, 0, 0, 0, 10, 20, 640);
		Append(list, list.MessageBuffers[0], 1, 0);
		Append(list, list.MessageBuffers[1], 2, 0);
		list.IsEdit = true;
		list.EditLabel = new Label(scratch, 0, 0);
	}
	Check("destructor: every label deleted", destroyed == 3);
}

void Lookup()
{
	MessageListClass list;
	Check("lookup: an empty list", list.GetLabel(5) == nullptr && list.GetMessage(5) == nullptr);
	Label * const first = Append(list, list.MessageBuffers[0], 5, 0);
	Label * const second = Append(list, list.MessageBuffers[1], 9, 0);
	Label * const third = Append(list, list.MessageBuffers[2], 5, 0);
	Label * const fourth = Append(list, list.MessageBuffers[3], -1, 0);
	(void)third;
	Check("label: by id", list.GetLabel(9) == second);
	Check("label: the first of two with the id", list.GetLabel(5) == first);
	Check("label: a negative id", list.GetLabel(-1) == fourth);
	Check("label: unknown", list.GetLabel(7) == nullptr && list.GetLabel(0) == nullptr);
	Check("message: by id", list.GetMessage(9) == list.MessageBuffers[1]);
	Check("message: the first of two with the id", list.GetMessage(5) == list.MessageBuffers[0]);
	Check("message: unknown", list.GetMessage(7) == nullptr);
}

void Edit()
{
	MessageListClass list;
	GadgetClass other;
	GadgetClass * const focusedBefore = GadgetClass::Focused;

	// Nothing typed: nothing happens (there is no label to ask).
	other.SetFocus();
	list.SetEditFocus();
	Check("focus: nothing typed", GadgetClass::Focused == &other && !list.HasEditFocus());
	list.SetEditColor(12);

	Label * const edit = new Label(scratch, 0, 0);
	list.EditLabel = edit;
	Check("focus: a label alone is not a typed line", !list.HasEditFocus());
	list.SetEditColor(12);
	Check("color: not without a typed line", edit->ColorSchemeIndex == 0);

	list.IsEdit = true;
	Check("focus: not yet", !list.HasEditFocus());
	list.SetEditFocus();
	Check("focus: the typed line takes the keyboard", GadgetClass::Focused == edit && list.HasEditFocus());
	other.SetFocus();
	Check("focus: taken away", !list.HasEditFocus());
	list.SetEditColor(12);
	Check("color: the typed line's scheme", edit->ColorSchemeIndex == 12);

	// The typed text starts after the prompt.
	Check("edit buffer: the start", list.GetEditBuffer() == list.EditBuffer);
	list.EditInitialPos = 7;
	Check("edit buffer: after the prompt", list.GetEditBuffer() == list.EditBuffer + 7);

	other.KillFocus();
	GadgetClass::Focused = focusedBefore;
	// The destructor deletes the typed line.
}

void Manage()
{
	TickStopwatch const saved = TickStopwatch::Instance;
	// A standing stopwatch reads what it gathered.
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 1000;
	Check("stopwatch: standing", TickStopwatch::Instance.Value() == 1000);

	MessageListClass list;
	list.Init(0, 100, 14, 100, 0, 0, 0, 0, 10, 20, 640);
	Check("manage: an empty list", list.Manage() == 0);

	WideChar other[4] = u"own";
	Label * const stays = Append(list, list.MessageBuffers[0], 1, 0);
	Append(list, list.MessageBuffers[3], 2, 999);
	Label * const onTime = Append(list, list.MessageBuffers[5], 3, 1000);
	Append(list, list.MessageBuffers[13], 4, 500);
	Append(list, other, 5, -5);
	Label * const later = Append(list, list.MessageBuffers[7], 6, 1001);
	for (WideChar & available : list.BufferAvail) {
		available = 0;
	}

	destroyed = 0;
	Check("manage: something went", list.Manage() == 1);
	// 999, 500 and -5 lie before tick 1000; 0 stays, 1000 is not yet past.
	Check("manage: the three overdue lines deleted", destroyed == 3);
	Check("manage: the others in order", list.MessageList == stays && stays->GetNext() == onTime
		&& onTime->GetNext() == later && later->GetNext() == nullptr);
	Check("manage: their buffers are free", list.BufferAvail[3] == 1 && list.BufferAvail[13] == 1);
	bool othersKept = true;
	for (int i = 0; i < MessageListClass::MaxMessages; ++i) {
		if (i != 3 && i != 13) {
			othersKept = othersKept && list.BufferAvail[i] == 0;
		}
	}
	Check("manage: no other buffer is freed", othersKept);
	Check("manage: the lines move up", stays->Y == 100 && onTime->Y == 119 && later->Y == 138);

	// Nothing overdue: nothing moves.
	stays->Y = 7;
	destroyed = 0;
	Check("manage: nothing overdue", list.Manage() == 0 && destroyed == 0 && stays->Y == 7);

	// One tick later the 1000 line goes; with a typed line on top the rest
	// starts one line lower.
	TickStopwatch::Instance.Accumulated = 1001;
	list.IsEdit = true;
	list.AdjustEdit = true;
	list.EditLabel = new Label(scratch, 0, 0);
	Check("manage: one tick later", list.Manage() == 1 && destroyed == 1);
	Check("manage: below the typed line", list.MessageList == stays && stays->GetNext() == later && stays->Y == 119
		&& later->Y == 138 && list.BufferAvail[5] == 1);

	// The head goes: the list starts at the next line.
	stays->UserData1 = reinterpret_cast<void *>(static_cast<std::intptr_t>(1));
	destroyed = 0;
	Check("manage: the first line overdue", list.Manage() == 1 && destroyed == 1 && list.MessageList == later
		&& later->Y == 119 && list.BufferAvail[0] == 1);
	TickStopwatch::Instance.Accumulated = 5000;
	Check("manage: the last line", list.Manage() == 1 && list.MessageList == nullptr && list.BufferAvail[7] == 1);

	// A running stopwatch adds the time since it started.
	TickStopwatch::Instance = saved;
	TickStopwatch::Instance.Accumulated = 50;
	int const reading = TickStopwatch::Instance.Value();
	Check("stopwatch: running", reading >= 50 && (saved.Started == -1 || reading >= 50));
	TickStopwatch::Instance = saved;
}

void Counting()
{
	MessageListClass list;
	list.Init(0, 50, 14, 100, 0, 0, 0, 0, 10, 20, 640);
	Check("count: none", list.NumMessages() == 0);
	list.ComputeY();

	Label * const a = Append(list, list.MessageBuffers[0], 1, 0);
	Label * const b = Append(list, list.MessageBuffers[1], 2, 0);
	Label * const c = Append(list, list.MessageBuffers[2], 3, 0);
	Check("count: three lines", list.NumMessages() == 3);
	list.ComputeY();
	Check("y: stacked from the list's Y", a->Y == 50 && b->Y == 69 && c->Y == 88);

	// Only a typed line that sits on top counts and takes a row.
	list.AdjustEdit = true;
	Check("count: on top but nothing typed", list.NumMessages() == 3);
	list.IsEdit = true;
	list.EditLabel = new Label(scratch, 0, 0);
	Check("count: a typed line on top", list.NumMessages() == 4);
	list.ComputeY();
	Check("y: one row lower under the typed line", a->Y == 69 && b->Y == 88 && c->Y == 107);
	list.AdjustEdit = false;
	Check("count: a typed line elsewhere", list.NumMessages() == 3);
	list.ComputeY();
	Check("y: a typed line elsewhere takes no row", a->Y == 50 && b->Y == 69 && c->Y == 88);

	// SetWidth: 8 less, to every line and the typed line.
	list.SetWidth(300);
	Check("width: stored less 8", list.Width == 292);
	Check("width: every line", a->PixWidth == 292 && b->PixWidth == 292 && c->PixWidth == 292);
	Check("width: the typed line", list.EditLabel->PixWidth == 292);
	list.IsEdit = false;
	list.SetWidth(108);
	Check("width: not the edit label while nothing is typed", list.Width == 100 && a->PixWidth == 100
		&& list.EditLabel->PixWidth == 292);
	list.IsEdit = true;
}

void Trim()
{
	MessageListClass list;
	WideChar source[64];
	WideChar dest[64];

	// The first blank: characters 1..6, the blank included.
	Copy(source, u"hello world again");
	Copy(dest, u"????");
	Check("trim: up to the first blank", list.TrimMessage(dest, source, 1, 17, 0) == 6
		&& WideEquals(dest, u"hello ") && WideEquals(source, u"world again"));

	// The last blank within the window: character 12.
	Copy(source, u"hello world again");
	Check("trim: up to the last blank", list.TrimMessage(dest, source, 1, 17, 1) == 12
		&& WideEquals(dest, u"hello world ") && WideEquals(source, u"again"));

	// The window ends before the second blank.
	Copy(source, u"hello world again");
	Check("trim: the last blank inside the window", list.TrimMessage(dest, source, 1, 11, 1) == 6
		&& WideEquals(dest, u"hello ") && WideEquals(source, u"world again"));

	// No blank in the window: the minimum.
	Copy(source, u"abcdefgh");
	Check("trim: no blank cuts at the minimum", list.TrimMessage(dest, source, 3, 5, 0) == 3
		&& WideEquals(dest, u"abc") && WideEquals(source, u"defgh"));
	Copy(source, u"ab cdef");
	Check("trim: a blank before the window does not count", list.TrimMessage(dest, source, 4, 6, 1) == 4
		&& WideEquals(dest, u"ab c") && WideEquals(source, u"def"));

	// The window ends with the text.
	Copy(source, u"ab cd");
	Check("trim: the window ends with the text", list.TrimMessage(dest, source, 1, 100, 1) == 3
		&& WideEquals(dest, u"ab ") && WideEquals(source, u"cd"));

	// Any character below 0x21 is a blank.
	Copy(source, u"ab\tcd");
	Check("trim: a tab is a blank", list.TrimMessage(dest, source, 1, 5, 0) == 3
		&& WideEquals(dest, u"ab\t") && WideEquals(source, u"cd"));

	// No destination: the source is cut all the same.
	Copy(source, u"one two");
	Check("trim: without a destination", list.TrimMessage(nullptr, source, 1, 7, 0) == 4 && WideEquals(source, u"two"));

	// The whole text.
	Copy(source, u"abc");
	Check("trim: all of it", list.TrimMessage(dest, source, 3, 3, 0) == 3 && WideEquals(dest, u"abc") && source[0] == 0);

	// A minimum below 1: nothing.
	Copy(source, u"abc def");
	Copy(dest, u"keep");
	Check("trim: a minimum of 0 does nothing", list.TrimMessage(dest, source, 0, 7, 0) == 0
		&& WideEquals(dest, u"keep") && WideEquals(source, u"abc def"));
	Check("trim: a negative minimum does nothing", list.TrimMessage(dest, source, -3, 7, 1) == 0
		&& WideEquals(source, u"abc def"));

	// A minimum beyond the text: one past it copies the text and its
	// terminator and moves nothing; further past, the executable moves a
	// negative count (a fault), and FIX TrimMessagePastText answers as
	// for one past: the count asked, the whole text in `dest`, the source
	// as it was.
	Copy(source, u"abc");
	Copy(dest, u"????????");
	Check("trim: a minimum one past the text", list.TrimMessage(dest, source, 4, 10, 0) == 4
		&& WideEquals(dest, u"abc") && WideEquals(source, u"abc"));
	if constexpr (Fixes::Enabled) {
		Check("trim: a minimum far past the text (fixed)", list.TrimMessage(dest, source, 6, 10, 1) == 6
			&& WideEquals(dest, u"abc") && WideEquals(source, u"abc"));
	}
}

} // namespace

int main()
{
	Construction();
	Init();
	Destruction();
	Lookup();
	Edit();
	Manage();
	Counting();
	Trim();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
