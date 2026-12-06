// The trampolines of the game's window and dialog procedures
// (platform/windowprocedures.h).
#include "platform/windowprocedures.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>

#include <array>
#include <cstdlib>
#include <map>
#include <mutex>
#include <utility>
#endif

namespace Platform {

#ifdef _WIN32

namespace {

// Enough for every window and dialog procedure of the game (the owner-draw
// eighteen, the main window's, the dialogs'). Modelling: running out is a
// fault of this port, not the game's; it aborts.
constexpr int SlotCount = 256;

struct Slot
{
	std::uintptr_t Procedure; // the game's name
	WindowProcedure Target;   // what the trampoline calls
};

Slot Slots[SlotCount] = {};
int SlotsUsed = 0;

std::mutex & Slots_Lock()
{
	static std::mutex lock;
	return lock;
}

template <int N>
LRESULT CALLBACK Trampoline(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
	return static_cast<LRESULT>(Slots[N].Target(window, message, static_cast<std::uintptr_t>(wParam),
		static_cast<std::intptr_t>(lParam)));
}

template <int... N>
constexpr std::array<WNDPROC, sizeof...(N)> Make_Trampolines(std::integer_sequence<int, N...>)
{
	return {{&Trampoline<N>...}};
}

std::array<WNDPROC, SlotCount> const Trampolines = Make_Trampolines(std::make_integer_sequence<int, SlotCount>());

WNDPROC Trampoline_At(int index)
{
	return Trampolines[static_cast<std::size_t>(index)];
}

// Whether `address` is code of this program's own module (the converted
// functions are; the system's procedures are in its DLLs).
bool In_Own_Module(std::uintptr_t address)
{
	HMODULE module = nullptr;
	if (!::GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
			reinterpret_cast<char const *>(address), &module)) {
		return false;
	}
	return module == ::GetModuleHandleA(nullptr);
}

} // namespace

std::uintptr_t System_Procedure(std::uintptr_t procedure)
{
	if (procedure == 0) {
		return 0;
	}
	std::lock_guard<std::mutex> const hold(Slots_Lock());
	for (int i = 0; i < SlotsUsed; ++i) {
		if (Slots[i].Procedure == procedure) {
			return reinterpret_cast<std::uintptr_t>(Trampoline_At(i));
		}
		if (reinterpret_cast<std::uintptr_t>(Trampoline_At(i)) == procedure) {
			return procedure; // a trampoline already
		}
	}
	WindowProcedure target = Converted_Procedure_At(procedure);
	if (target == nullptr) {
		if (!In_Own_Module(procedure)) {
			return procedure; // the system's
		}
		target = reinterpret_cast<WindowProcedure>(procedure);
	}
	if (SlotsUsed == SlotCount) {
		std::abort();
	}
	Slots[SlotsUsed] = Slot{procedure, target};
	return reinterpret_cast<std::uintptr_t>(Trampoline_At(SlotsUsed++));
}

std::uintptr_t Game_Procedure(std::uintptr_t system)
{
	std::lock_guard<std::mutex> const hold(Slots_Lock());
	for (int i = 0; i < SlotsUsed; ++i) {
		if (reinterpret_cast<std::uintptr_t>(Trampoline_At(i)) == system) {
			return Slots[i].Procedure;
		}
	}
	return system;
}

#else

std::uintptr_t System_Procedure(std::uintptr_t procedure)
{
	return procedure;
}

std::uintptr_t Game_Procedure(std::uintptr_t system)
{
	return system;
}

#endif

} // namespace Platform
