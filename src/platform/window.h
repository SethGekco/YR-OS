#pragma once

#include <cstdint>

// Platform shim, not a conversion: the pieces of the Windows message and
// shared-memory interfaces the converted code names.
namespace Platform {

// The Windows MSG a message pump hands on (0x1C bytes in the executable:
// hwnd +0x00, message +0x04, wParam +0x08, lParam +0x0C, time +0x10,
// pt +0x14).
struct Message
{
	void * Window = nullptr;   // +0x00
	unsigned Id = 0;           // +0x04
	std::uintptr_t WParam = 0; // +0x08
	std::intptr_t LParam = 0;  // +0x0C
	unsigned Time = 0;         // +0x10
	int X = 0;                 // +0x14
	int Y = 0;                 // +0x18
};

// Stands in for MapViewOfFileEx(handle, FILE_MAP_ALL_ACCESS, 0, 0, 0,
// null): the address a shared section is mapped at, or null when it cannot
// be mapped. There are no Windows sections on the host: the answer is
// null unless a mapper is installed (the tests install one).
void * Map_Shared_Section(std::intptr_t handle);
extern void * (*SharedSectionMapper)(std::intptr_t handle);

} // namespace Platform
