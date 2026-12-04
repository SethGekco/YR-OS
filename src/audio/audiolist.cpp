#include "audio/audiolist.h"
#include "runtime/fixes.h"

#include <cstddef>
#include <new>

// gamemd 0x4072C0 AudioListNode::InitHead() (?)
void AudioListNode::InitHead()
{
	Next = this;
	Prev = this;
	Key = reinterpret_cast<std::uintptr_t>(this);
}

// gamemd 0x4072D0 AudioListNode::InitNode() (?)
void AudioListNode::InitNode()
{
	Next = this;
	Prev = this;
	Key = 0;
}

// gamemd 0x407420 AudioListNode::AddTail(AudioListNode *) (?)
void AudioListNode::AddTail(AudioListNode * node)
{
	// The list arrives in ECX, the node in EDX.
	AudioListNode * const last = Prev;
	node->Next = this;
	node->Prev = last;
	Prev = node;
	node->Prev->Next = node;
}

// gamemd 0x407440 AudioListNode::AddHead(AudioListNode *) (?)
void AudioListNode::AddHead(AudioListNode * node)
{
	node->Prev = this;
	node->Next = Next;
	Next = node;
	node->Next->Prev = node;
}

// gamemd 0x4072E0 AudioListNode::AddSorted(AudioListNode *) (?)
int AudioListNode::AddSorted(AudioListNode * node)
{
	// The keys are compared as signed words.
	std::intptr_t const key = static_cast<std::intptr_t>(node->Key);
	int passed = 0;
	AudioListNode * entry = this;
	for (;;) {
		entry = entry->Next;
		// A null link or the head (its key is its own address) ends the
		// walk: the node goes to the end.
		if (entry == nullptr || entry->Key == reinterpret_cast<std::uintptr_t>(entry)) {
			node->Next = this;
			node->Prev = Prev;
			Prev = node;
			node->Prev->Next = node;
			return passed;
		}
		if (key <= static_cast<std::intptr_t>(entry->Key)) {
			break;
		}
		++passed;
	}
	node->Next = entry;
	node->Prev = entry->Prev;
	entry->Prev = node;
	node->Prev->Next = node;
	return passed;
}

// gamemd 0x407330 AudioListNode::AddSortedDescending(AudioListNode *) (?)
void AudioListNode::AddSortedDescending(AudioListNode * node)
{
	// The list arrives in ECX, the node in EDX; the keys are compared as
	// signed words.
	std::intptr_t const key = static_cast<std::intptr_t>(node->Key);
	AudioListNode * entry = this;
	for (;;) {
		entry = entry->Next;
		// A null link or the head (its key is its own address) ends the
		// walk: the node goes to the end.
		if (entry == nullptr || entry->Key == reinterpret_cast<std::uintptr_t>(entry)) {
			node->Next = this;
			node->Prev = Prev;
			Prev = node;
			node->Prev->Next = node;
			return;
		}
		if (static_cast<std::intptr_t>(entry->Key) <= key) {
			break;
		}
	}
	node->Next = entry;
	node->Prev = entry->Prev;
	entry->Prev = node;
	node->Prev->Next = node;
}

// gamemd 0x407380 AudioListNode::MoveAllBefore(AudioListNode *) (?)
void AudioListNode::MoveAllBefore(AudioListNode * node)
{
	AudioListNode * const first = Next;
	AudioListNode * const last = Prev;
	if (first == this) {
		return;
	}
	AudioListNode * const before = node->Prev;
	before->Next = first;
	first->Prev = before;
	last->Next = node;
	node->Prev = last;
	InitHead(); // in line
}

// gamemd 0x407400 AudioListNode::GetAt(int) (?)
AudioListNode * AudioListNode::GetAt(int index)
{
	for (AudioListNode * entry = Next; entry != this; entry = entry->Next) {
		int const left = index;
		--index;
		if (left == 0) {
			return entry;
		}
	}
	return nullptr;
}

// gamemd 0x407450 AudioListNode::Remove() (?)
void AudioListNode::Remove()
{
	Prev->Next = Next;
	Next->Prev = Prev;
	Next = this;
	Prev = this;
}

// gamemd 0x4073B0 AudioListNode::Count() const (?)
int AudioListNode::Count() const
{
	int count = 0;
	for (AudioListNode const * entry = Next; entry != this; entry = entry->Next) {
		++count;
	}
	return count;
}

// gamemd 0x4073C0 AudioListNode::First(AudioListNode *) (?)
AudioListNode * AudioListNode::First(AudioListNode * list)
{
	if (list == nullptr) {
		return nullptr;
	}
	AudioListNode * const first = list->Next;
	if (first != nullptr && first->Key == reinterpret_cast<std::uintptr_t>(first)) {
		return nullptr;
	}
	return first;
}

// gamemd 0x4035D0 AudioListNode::Step(AudioListNode **) (?)
// gamemd 0x402C20 AudioListNode::Step(AudioListNode **) (?) (the same instructions)
// gamemd 0x4031F0 AudioListNode::Step(AudioListNode **) (?) (the same instructions)
AudioListNode * AudioListNode::Step(AudioListNode ** cursor)
{
	if (*cursor != nullptr) {
		*cursor = Next_(*cursor); // 0x4073E0
	}
	return *cursor;
}

// gamemd 0x4073E0 AudioListNode::Next_(AudioListNode *) (?)
AudioListNode * AudioListNode::Next_(AudioListNode * node)
{
	// Byte for byte the body of 0x4073C0.
	if (node == nullptr) {
		return nullptr;
	}
	AudioListNode * const next = node->Next;
	if (next != nullptr && next->Key == reinterpret_cast<std::uintptr_t>(next)) {
		return nullptr;
	}
	return next;
}

// gamemd 0x407470 AudioListNode::GetFirst() (?)
AudioListNode * AudioListNode::GetFirst()
{
	AudioListNode * const first = Next;
	if (first != nullptr && first->Key == reinterpret_cast<std::uintptr_t>(first)) {
		return nullptr;
	}
	return first;
}

// gamemd 0x407480 AudioListNode::GetLast() (?)
AudioListNode * AudioListNode::GetLast()
{
	// The previous entry is read without a null check.
	AudioListNode * const last = Prev;
	if (last->Key == reinterpret_cast<std::uintptr_t>(last)) {
		return nullptr;
	}
	return last;
}

namespace {

// The host's stand-ins for the executable's two 8-byte prefixes: both keep
// the block that follows aligned for any type.
constexpr std::size_t Alignment = alignof(std::max_align_t);
constexpr std::size_t Prefix = (sizeof(void *) + Alignment - 1) / Alignment * Alignment;

} // namespace

// gamemd 0x4074D0 AudioPoolTag::Create(unsigned, unsigned) (?)
AudioPoolTag * AudioPoolTag::Create(unsigned count, unsigned size)
{
	// The count arrives in ECX, the size in EDX. The executable asks for
	// count * (size + 8) + 8 bytes; a null answer is passed on.
	std::size_t const stride = Prefix + (size + Alignment - 1) / Alignment * Alignment;
	void * const memory = ::operator new(Prefix + stride * count, std::nothrow);
	if (memory == nullptr) {
		return nullptr;
	}
	AudioPoolTag * const pool = static_cast<AudioPoolTag *>(memory);
	unsigned char * item = static_cast<unsigned char *>(memory) + Prefix;
	if constexpr (Fixes::Enabled) {
		// FIX AudioPoolEmptyCount: the executable links count - 1 =
		// 0xFFFFFFFF items past its 8-byte block for a count of 0 (a
		// fault); this hands out nothing then.
		if (count == 0) {
			pool->Free = nullptr;
			return pool;
		}
	}
	// A count of 0 links count - 1 = 0xFFFFFFFF items past the block.
	pool->Free = reinterpret_cast<Item *>(item);
	for (unsigned left = count - 1; left != 0; --left) {
		unsigned char * const next = item + stride;
		reinterpret_cast<Item *>(item)->Next = reinterpret_cast<Item *>(next);
		item = next;
	}
	reinterpret_cast<Item *>(item)->Next = nullptr;
	return pool;
}

// gamemd 0x407510 AudioPoolTag::Destroy(AudioPoolTag *) (?)
void AudioPoolTag::Destroy(AudioPoolTag * pool)
{
	::operator delete(pool);
}

// gamemd 0x407520 AudioPoolTag::Take() (?)
void * AudioPoolTag::Take()
{
	Item * const item = Free;
	if (item == nullptr) {
		return nullptr;
	}
	Free = item->Next;
	return reinterpret_cast<unsigned char *>(item) + Prefix; // the executable: item + 8
}

// gamemd 0x407490 AudioListNode::NextWrapped() (?)
AudioListNode * AudioListNode::NextWrapped()
{
	AudioListNode * node = Next; // unchecked
	if (node->Key != reinterpret_cast<std::uintptr_t>(node)) {
		return node;
	}
	node = node->Next; // over the head
	if (node->Key != reinterpret_cast<std::uintptr_t>(node)) {
		return node;
	}
	return nullptr;
}

// gamemd 0x4074B0 AudioListNode::PrevWrapped() (?)
AudioListNode * AudioListNode::PrevWrapped()
{
	AudioListNode * node = Prev; // unchecked
	if (node->Key != reinterpret_cast<std::uintptr_t>(node)) {
		return node;
	}
	node = node->Prev; // over the head
	if (node->Key != reinterpret_cast<std::uintptr_t>(node)) {
		return node;
	}
	return nullptr;
}

// gamemd 0x407530 AudioPoolTag::Give(void *) (?)
void AudioPoolTag::Give(void * block)
{
	// The pool arrives in ECX, the block in EDX.
	Item * const item = reinterpret_cast<Item *>(static_cast<unsigned char *>(block) - Prefix);
	item->Next = Free;
	Free = item;
}

// gamemd 0x407540 AudioPoolTag::FreeCount() const (?)
int AudioPoolTag::FreeCount() const
{
	int count = 0;
	for (Item const * item = Free; item != nullptr; item = item->Next) { // +0x00
		++count;
	}
	return count;
}
