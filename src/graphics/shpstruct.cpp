#include "graphics/shpstruct.h"

#include <cstdlib>
#include <new>

SHPReference * SHPReference::First = nullptr;

// gamemd 0x69E500 SHPStruct::~SHPStruct()
SHPStruct::~SHPStruct()
{
	// Nothing for a plain shape: its frames live in the allocation that is
	// freed by whoever deletes it.
	if (Type != -1) {
		return;
	}
	SHPReference * const self = static_cast<SHPReference *>(this);
	if (self->Loaded) {
		if (self->Data != nullptr) {
			// The loaded shape is destroyed the same way (it is never a
			// reference itself, so that does nothing) and freed.
			SHPStruct * const data = self->Data;
			data->~SHPStruct();
			::operator delete(data);
		}
		self->Data = nullptr;
		self->Loaded = false;
	}
	// Out of the list of references.
	if (self->Next != nullptr) {
		self->Next->Prev = self->Prev;
	}
	if (self->Prev == nullptr) {
		SHPReference::First = self->Next;
	} else {
		self->Prev->Next = self->Next;
	}
	if (self->Filename != nullptr) {
		std::free(self->Filename);
		self->Filename = nullptr;
	}
}
