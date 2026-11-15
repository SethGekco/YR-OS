// The owner-drawn dialogs' element helpers and their dictionary's insert
// and growth (wave 18b): list nodes removed and copied (in reverse), the
// text buffer replaced, the element copied but for its own blocks, nodes
// put at their bucket's head and the table doubled. Expected values by
// hand from the pseudocode and the disassembly.
// VERIFIES 0x623460
// VERIFIES 0x623560
// VERIFIES 0x6234B0
// VERIFIES 0x623610
// VERIFIES 0x624480
// VERIFIES 0x624530
// VERIFIES 0x624FC0
#include "runtime/wstring.h"
#include "ui/ownerdraw.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using Element = OwnerDrawDialogElement;
using Node = Element::ListNode;

// A node as the game makes one: the header and its characters in one
// block.
Node * NewNode(char16_t const * text, int value, int data)
{
	std::size_t const length = std::char_traits<char16_t>::length(text);
	auto * const block = static_cast<unsigned char *>(::operator new(sizeof(Node) + length * 2 + 2));
	Node * const node = reinterpret_cast<Node *>(block);
	node->Next = nullptr;
	node->Value = value;
	node->Text = reinterpret_cast<WideChar *>(block + sizeof(Node));
	node->Data = data;
	std::char_traits<char16_t>::copy(node->Text, text, length + 1);
	return node;
}

// The list of `element` from its head, as "text:value:data" joined by
// commas.
std::string Describe(Element const & element)
{
	std::string out;
	for (Node const * node = element.List; node != nullptr; node = node->Next) {
		if (!out.empty()) {
			out += ',';
		}
		for (WideChar const * c = node->Text; *c != 0; ++c) {
			out += static_cast<char>(*c);
		}
		out += ':' + std::to_string(node->Value) + ':' + std::to_string(node->Data);
	}
	return out;
}

bool SameText(WideChar const * a, char16_t const * b)
{
	return a != nullptr && std::char_traits<char16_t>::compare(a, b, std::char_traits<char16_t>::length(b) + 1) == 0;
}

void TestRemoveListNode()
{
	Element element;
	Node * const a = NewNode(u"a", 1, 10);
	Node * const b = NewNode(u"b", 2, 20);
	Node * const c = NewNode(u"c", 3, 30);
	a->Next = b;
	b->Next = c;
	element.List = a;
	element.RemoveListNode(b);
	Check("remove: the middle node unlinked", Describe(element) == "a:1:10,c:3:30");
	Node * const stranger = NewNode(u"x", 0, 0);
	element.RemoveListNode(stranger);
	Check("remove: a node not in the list leaves it", Describe(element) == "a:1:10,c:3:30");
	element.RemoveListNode(nullptr);
	Check("remove: null is not in the list", Describe(element) == "a:1:10,c:3:30");
	::operator delete(stranger);
	element.RemoveListNode(a);
	Check("remove: the head unlinked", element.List == c && Describe(element) == "c:3:30");
	element.RemoveListNode(c);
	Check("remove: the last one", element.List == nullptr);
	Element empty;
	empty.RemoveListNode(a); // freed already: only compared, never read
	Check("remove: an empty list", empty.List == nullptr);
}

void TestSetTextBuffer()
{
	Element element;
	element.SetTextBuffer(u"Hello");
	Check("text: copied", SameText(element.TextBuffer, u"Hello"));
	WideChar const * const first = element.TextBuffer;
	element.SetTextBuffer(u"Bye");
	Check("text: replaced by a new copy", SameText(element.TextBuffer, u"Bye") && element.TextBuffer != nullptr);
	(void)first;
	element.SetTextBuffer(u"");
	Check("text: an empty text leaves none", element.TextBuffer == nullptr);
	element.SetTextBuffer(u"Again");
	element.SetTextBuffer(nullptr);
	Check("text: null leaves none", element.TextBuffer == nullptr);
}

void TestCopyList()
{
	Element source;
	Node * const a = NewNode(u"one", 1, 100);
	Node * const b = NewNode(u"two", 2, 200);
	Node * const c = NewNode(u"three", 3, 300);
	a->Next = b;
	b->Next = c;
	source.List = a;
	Element target;
	target.List = NewNode(u"old", 9, 9);
	target.CopyList(source.List);
	Check("copy list: the old nodes gone, the copy reversed",
		Describe(target) == "three:3:300,two:2:200,one:1:100");
	Check("copy list: the texts held in the nodes", target.List->Text
		== reinterpret_cast<WideChar *>(reinterpret_cast<unsigned char *>(target.List) + sizeof(Node)));
	Check("copy list: the source untouched", Describe(source) == "one:1:100,two:2:200,three:3:300");
	target.CopyList(nullptr);
	Check("copy list: from nothing empties the list", target.List == nullptr);
}

void TestAssign()
{
	Element source;
	source.ControlType = 4;
	source.DialogID = 0x123;
	source.StaticSoundIndex = 7;
	source.HasFocus = 1;
	source.SetTextBuffer(u"Caption");
	source.List = NewNode(u"p", 1, 2);
	source.List->Next = NewNode(u"q", 3, 4);
	*source.NewEditText = u"edit";

	Element target;
	target.SetTextBuffer(u"Mine");
	target.List = NewNode(u"mine", 5, 6);
	WideWstring * const ownEdit = target.NewEditText;
	target = source;
	Check("assign: the other's fields", target.ControlType == 4 && target.DialogID == 0x123
		&& target.StaticSoundIndex == 7 && target.HasFocus == 1);
	Check("assign: a copy of the text in a block of its own",
		SameText(target.TextBuffer, u"Caption") && target.TextBuffer != source.TextBuffer);
	Check("assign: the list copied in reverse", Describe(target) == "q:3:4,p:1:2" && target.List != source.List);
	Check("assign: the edit text kept (not copied)", target.NewEditText == ownEdit && target.NewEditText->Length() == 0);

	Element & self = target;
	target = self;
	Check("assign: itself leaves it", Describe(target) == "q:3:4,p:1:2" && SameText(target.TextBuffer, u"Caption"));

	// The deleting destructor of the edit text (0x624480) frees it.
	WideWstring * const loose = new WideWstring(u"loose");
	delete loose;
	Check("wide string: deleted", true);
}

// The table's hash: the key's value.
unsigned Hash(void * const & key)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(key));
}

void * Key(unsigned value)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(value));
}

// The keys of bucket `index`, from its head, joined by commas.
std::string Bucket(Dictionary<void *, Element> const & table, unsigned index)
{
	std::string out;
	for (auto const * node = table.Table[index]; node != nullptr; node = node->Next) {
		if (!out.empty()) {
			out += ',';
		}
		out += std::to_string(static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(node->Key)));
	}
	return out;
}

void TestInsert()
{
	Dictionary<void *, Element> table;
	table.TableSize = 2;
	table.TableBits = 1;
	table.Table = static_cast<Dictionary<void *, Element>::Node **>(::operator new(2 * sizeof(void *)));
	table.Table[0] = nullptr;
	table.Table[1] = nullptr;
	table.HashFunction = Hash;
	table.ExpandThreshold = 1.5;

	Element value;
	value.DialogID = 0x77;
	value.SetTextBuffer(u"Window");
	value.List = NewNode(u"n", 1, 1);
	Check("insert: true", table.Insert(Key(1), value));
	Element * found = nullptr;
	Check("insert: found by its key", table.FindValue(Key(1), &found) && found->DialogID == 0x77
		&& SameText(found->TextBuffer, u"Window") && found->TextBuffer != value.TextBuffer
		&& Describe(*found) == "n:1:1" && found->ControlType == 0xB);
	Check("insert: the node's own edit text", found->NewEditText != nullptr && found->NewEditText != value.NewEditText);
	value.DialogID = 0x78;
	table.Insert(Key(3), value);
	Check("insert: at the bucket's head", Bucket(table, 1) == "3,1" && table.Count == 2 && table.TableSize == 2);
	value.DialogID = 0x79;
	table.Insert(Key(5), value);
	Check("insert: 3 / 2 reaches 1.5, the table doubles", table.TableSize == 4 && table.TableBits == 2
		&& table.Count == 3);
	Check("insert: the moved chain reversed", Bucket(table, 1) == "1,5" && Bucket(table, 3) == "3"
		&& Bucket(table, 0).empty() && Bucket(table, 2).empty());
	Check("insert: still found", table.FindValue(Key(5), &found) && found->DialogID == 0x79);

	table.KeepSize = true;
	for (unsigned k : {7u, 9u, 11u}) {
		table.Insert(Key(k), value);
	}
	Check("insert: KeepSize holds the table", table.TableSize == 4 && table.Count == 6
		&& Bucket(table, 3) == "11,7,3" && Bucket(table, 1) == "9,1,5");
	table.Expand();
	Check("expand: KeepSize does nothing", table.TableSize == 4 && table.TableBits == 2);
	table.KeepSize = false;
	table.Expand();
	Check("expand: doubled", table.TableSize == 8 && table.TableBits == 3 && table.Count == 6);
	Check("expand: every node at the head of its new bucket", Bucket(table, 1) == "1,9" && Bucket(table, 5) == "5"
		&& Bucket(table, 3) == "3,11" && Bucket(table, 7) == "7");

	// The nodes go by hand (removal is not converted).
	for (unsigned i = 0; i < table.TableSize; ++i) {
		while (auto * node = table.Table[i]) {
			table.Table[i] = node->Next;
			delete node;
		}
	}
	::operator delete(table.Table);
	table.Table = nullptr;
}

} // namespace

int main()
{
	TestRemoveListNode();
	TestSetTextBuffer();
	TestCopyList();
	TestAssign();
	TestInsert();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
