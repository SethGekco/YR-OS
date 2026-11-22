#pragma once

// The lobby pass's message box (NetShare::Message_Box, 0x5E2CD0, wave 22a)
// run for real by the WOL tests that answered its seam before (wave 22w).
// A Scope makes the box's template found (the four ids the box opens:
// 0xD0, 0xFB, 0xFC, 0x126) and its dialog the stand-in window
// W22wBox::Window, and keeps what each box showed: its template's id, the
// buttons it made visible (WS_VISIBLE or'ed into their style) and its
// text (the message 0x4B2 to its control 0x5B0). The box is closed with
// the Scope's Answer:
//  - Turns 0 (the default) when the modal run starts (its message 0x4A9
//    with 1), so the box's service never runs;
//  - Turns 1 from the sleep at the end of the modal run's first turn, so
//    the service ran once. Pumped tells whether it pumped: the pump count
//    (0xAA0430) stepped twice in the run, once by the service's pump
//    (WOL::Pump, 0x77F900) and once by the run itself (0x7759E0).
// Everything else goes to the handlers installed before the Scope, which
// it puts back at its end. One Scope at a time.
#include "core/basicstructures.h"
#include "lobby/lobby.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "ui/inputmanagerclass.h"
#include "ui/ui.h"

#include <cstdint>
#include <string>
#include <thread>
#include <chrono>
#include <vector>

namespace W22wBox {

struct Shown
{
	int Dialog = 0;           // the template's id
	std::vector<int> Buttons; // made visible, in order
	std::u16string Text;
	bool Pumped = false;      // Turns 1 only
};

inline char Window = 0;            // the box's dialog
inline char Controls[0x600] = {};  // its controls, by id
inline char Template = 0;          // the template the resource lookup finds

struct Scope;
inline Scope * Active = nullptr;

struct Scope
{
	std::vector<Shown> Boxes;
	int Answer = 1; // the button the box is closed with
	int Turns = 0;

	explicit Scope(int answer = 1, int turns = 0)
		: Answer(answer)
		, Turns(turns)
		, Find(Platform::FindResourceHandler)
		, Load(Platform::LoadResourceHandler)
		, Lock(Platform::LockResourceHandler)
		, Create(Platform::CreateDialogIndirectHandler)
		, Item(Platform::DialogItemHandler)
		, Send(Platform::SendMessageHandler)
		, Long(Platform::WindowLongHandler)
		, SetLong(Platform::SetWindowLongHandler)
		, Sleep(Platform::SleepHandler)
	{
		Active = this;
		Platform::FindResourceHandler = &On_Find;
		Platform::LoadResourceHandler = &On_Load;
		Platform::LockResourceHandler = &On_Lock;
		Platform::CreateDialogIndirectHandler = &On_Create;
		Platform::DialogItemHandler = &On_Item;
		Platform::SendMessageHandler = &On_Send;
		Platform::WindowLongHandler = &On_Long;
		Platform::SetWindowLongHandler = &On_Set_Long;
		Platform::SleepHandler = &On_Sleep;
	}

	~Scope()
	{
		Platform::FindResourceHandler = Find;
		Platform::LoadResourceHandler = Load;
		Platform::LockResourceHandler = Lock;
		Platform::CreateDialogIndirectHandler = Create;
		Platform::DialogItemHandler = Item;
		Platform::SendMessageHandler = Send;
		Platform::WindowLongHandler = Long;
		Platform::SetWindowLongHandler = SetLong;
		Platform::SleepHandler = Sleep;
		Active = nullptr;
	}

	Scope(Scope const &) = delete;
	Scope & operator=(Scope const &) = delete;

	// The texts shown, in order.
	std::vector<std::u16string> Texts() const
	{
		std::vector<std::u16string> texts;
		for (Shown const & box : Boxes) {
			texts.push_back(box.Text);
		}
		return texts;
	}

private:
	void * (*Find)(void *, char const *, char const *);
	void * (*Load)(void *, void *);
	void * (*Lock)(void *);
	void * (*Create)(void *, void const *, void *, Platform::DialogProc, std::intptr_t);
	void * (*Item)(void *, int);
	std::intptr_t (*Send)(void *, unsigned, std::uintptr_t, std::intptr_t);
	std::intptr_t (*Long)(void *, int);
	std::intptr_t (*SetLong)(void *, int, std::intptr_t);
	void (*Sleep)(unsigned);
	int LastId = 0;
	int PumpsAtShow = 0;

	static bool Is_Control(void * window)
	{
		auto const * const at = static_cast<char const *>(window);
		return at >= Controls && at < Controls + sizeof(Controls);
	}

	static bool Box_Up()
	{
		for (int i = 0; i < UI::DialogCount; ++i) {
			if (UI::DialogStack[i].Window == &Window) {
				return true;
			}
		}
		return false;
	}

	static void * On_Find(void * module, char const * name, char const * type)
	{
		int const id = static_cast<int>(reinterpret_cast<std::uintptr_t>(name));
		if (id == 0xD0 || id == 0xFB || id == 0xFC || id == 0x126) {
			Active->LastId = id;
			return &Template;
		}
		return Active->Find != nullptr ? Active->Find(module, name, type) : nullptr;
	}

	static void * On_Load(void * module, void * resource)
	{
		if (resource == &Template) {
			return resource;
		}
		return Active->Load != nullptr ? Active->Load(module, resource) : nullptr;
	}

	static void * On_Lock(void * loaded)
	{
		if (loaded == &Template) {
			return loaded;
		}
		return Active->Lock != nullptr ? Active->Lock(loaded) : nullptr;
	}

	static void * On_Create(void * instance, void const * dialogTemplate, void * parent, Platform::DialogProc proc,
		std::intptr_t param)
	{
		if (dialogTemplate == &Template && proc == &NetShare::Message_Box_Proc) {
			Shown box;
			box.Dialog = Active->LastId;
			Active->Boxes.push_back(box);
			return &Window;
		}
		return Active->Create != nullptr ? Active->Create(instance, dialogTemplate, parent, proc, param) : nullptr;
	}

	static void * On_Item(void * dialog, int id)
	{
		if (dialog == &Window) {
			return id >= 0 && id < static_cast<int>(sizeof(Controls)) ? &Controls[id] : nullptr;
		}
		return Active->Item != nullptr ? Active->Item(dialog, id) : nullptr;
	}

	static std::intptr_t On_Send(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
	{
		if (window == &Controls[0x5B0] && message == 0x4B2 && !Active->Boxes.empty()) {
			std::u16string & text = Active->Boxes.back().Text;
			for (auto const * c = reinterpret_cast<WideChar const *>(lParam); c != nullptr && *c != 0; ++c) {
				text.push_back(static_cast<char16_t>(*c));
			}
			return 0;
		}
		if (window == &Window) {
			if (message == 0x4A9 && lParam == 1) { // the modal run starts
				Active->PumpsAtShow = MessagePumpCount;
				if (Active->Turns == 0) {
					UI::CloseDialog(&Window, Active->Answer);
				}
			} else if (message == 0x4A9 && lParam == 0 && !Active->Boxes.empty()) { // it ends
				Active->Boxes.back().Pumped = MessagePumpCount - Active->PumpsAtShow == 2;
			}
			return 0;
		}
		if (Is_Control(window)) {
			return 0;
		}
		return Active->Send != nullptr ? Active->Send(window, message, wParam, lParam) : 0;
	}

	static std::intptr_t On_Long(void * window, int index)
	{
		if (window == &Window || Is_Control(window)) {
			return 0;
		}
		return Active->Long != nullptr ? Active->Long(window, index) : 0;
	}

	static std::intptr_t On_Set_Long(void * window, int index, std::intptr_t value)
	{
		if (Is_Control(window)) {
			if (index == -16 && (value & 0x10000000) != 0 && !Active->Boxes.empty()) {
				Active->Boxes.back().Buttons.push_back(static_cast<int>(static_cast<char *>(window) - Controls));
			}
			return 0;
		}
		if (window == &Window) {
			return 0;
		}
		return Active->SetLong != nullptr ? Active->SetLong(window, index, value) : 0;
	}

	static void On_Sleep(unsigned milliseconds)
	{
		if (Active->Turns != 0 && Box_Up()) {
			UI::CloseDialog(&Window, Active->Answer);
			return;
		}
		if (Active->Sleep != nullptr) {
			Active->Sleep(milliseconds);
		} else if (milliseconds != 0) {
			std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
		}
	}
};

} // namespace W22wBox
