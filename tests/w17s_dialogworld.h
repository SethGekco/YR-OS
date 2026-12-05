#pragma once

// A small world of windows for the owner-drawn dialog code (wave 17a,
// shell pass): a few windows with a parent, a window and a client
// rectangle, a control id and a style, answered through the Platform
// handlers, the calls that change something recorded, and
// OwnerDraw::Dialogs as one bucket of up to eight entries (TableBits 0,
// so every key hashes to it). The same world as the Python model the
// expected values come from (re/briefs/w17s-tools/w17s_win.py).
#include "platform/dialogcontrol.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "platform/windowtree.h"
#include "ui/ownerdraw.h"
#include "w26d01_unstage.h"

#include <cstdint>
#include <vector>

namespace W17s {

struct Window
{
	void * Parent = nullptr;
	LTRBStruct Rect{};
	LTRBStruct Client{};
	int ID = 0;
	std::intptr_t Style = 0;
};

struct Move
{
	void * Target;
	int X;
	int Y;
	int Width;
	int Height;
	int Repaint;
};

struct Sent
{
	void * Target;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
};

int const WindowCount = 8;
inline Window Windows[WindowCount];
inline char Handles[WindowCount];
inline std::vector<Move> Moves;
inline std::vector<void *> Invalidated;
inline std::vector<Sent> Messages;
inline std::vector<void *> ParentAsked;

inline void * Handle(int index)
{
	return &Handles[index];
}

inline Window * Find(void * window)
{
	for (int i = 0; i < WindowCount; ++i) {
		if (window == &Handles[i]) {
			return &Windows[i];
		}
	}
	return nullptr;
}

using DialogDict = Dictionary<void *, OwnerDrawDialogElement>;
inline DialogDict::Node Nodes[WindowCount];
inline DialogDict::Node * Bucket[1];

inline unsigned HashToZero(void * const &)
{
	return 0;
}

// Every window empty, nothing recorded, no entries; the handlers installed.
inline void Reset()
{
	for (Window & window : Windows) {
		window = Window{};
	}
	Moves.clear();
	Invalidated.clear();
	Messages.clear();
	ParentAsked.clear();
	DialogDict & dict = OwnerDraw::Dialogs;
	dict.Table = Bucket;
	Unstage_Dialogs_At_Exit(); // the staged nodes are not freed at exit
	dict.TableSize = 1;
	dict.TableBits = 0;
	dict.HashFunction = &HashToZero;
	dict.Count = 0;
	Bucket[0] = nullptr;
	Platform::ParentHandler = [](void * window) -> void * {
		ParentAsked.push_back(window);
		Window const * const found = Find(window);
		return found != nullptr ? found->Parent : nullptr;
	};
	Platform::WindowRectHandler = [](void * window, LTRBStruct * rect) {
		Window const * const found = Find(window);
		*rect = found != nullptr ? found->Rect : LTRBStruct{};
		return 1;
	};
	Platform::ClientRectHandler = [](void * window, LTRBStruct * rect) {
		Window const * const found = Find(window);
		*rect = found != nullptr ? found->Client : LTRBStruct{};
		return 1;
	};
	Platform::DialogControlIdHandler = [](void * window) {
		Window const * const found = Find(window);
		return found != nullptr ? found->ID : 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		Window const * const found = Find(window);
		return found != nullptr && index == -16 ? found->Style : 0;
	};
	Platform::MoveWindowHandler = [](void * window, int x, int y, int width, int height, int repaint) {
		Moves.push_back(Move{window, x, y, width, height, repaint});
		return 1;
	};
	Platform::InvalidateRectHandler = [](void * window, void const *, int) {
		Invalidated.push_back(window);
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		Messages.push_back(Sent{window, message, wParam, lParam});
		return 0;
	};
}

inline void Uninstall()
{
	Platform::ParentHandler = nullptr;
	Platform::WindowRectHandler = nullptr;
	Platform::ClientRectHandler = nullptr;
	Platform::DialogControlIdHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::MoveWindowHandler = nullptr;
	Platform::InvalidateRectHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	OwnerDraw::Dialogs.Count = 0;
	Bucket[0] = nullptr;
}

// Window `index` in Dialogs (appended to the bucket's chain); its element,
// whose fields the caller sets.
inline OwnerDrawDialogElement & Enter(int index)
{
	DialogDict::Node & node = Nodes[index];
	node.Key = Handle(index);
	node.Next = nullptr;
	DialogDict::Node ** link = &Bucket[0];
	while (*link != nullptr) {
		link = &(*link)->Next;
	}
	*link = &node;
	++OwnerDraw::Dialogs.Count;
	return node.Value;
}

// A window `width` by `height` with its corner at (left, top); its client
// area the same size unless given.
inline LTRBStruct Box(int left, int top, int width, int height)
{
	return LTRBStruct{left, top, left + width, top + height};
}

} // namespace W17s
