#include "graphics/shpstruct.h"

#include "file/ccfileclass.h"

#include <cstdlib>
#include <cstring>
#include <new>

SHPReference * SHPReference::First = nullptr;
int SHPReference::NextIndex = 1;
SHPStruct * SHPStruct::ScratchData = nullptr;
int SHPStruct::ScratchSize = 0;
int SHPStruct::ScratchIndex = 0;

// gamemd 0x69E430 SHPReference::SHPReference(const char*)
SHPReference::SHPReference(char const * fileName)
{
	Index = NextIndex;
	++NextIndex;
	// _strdup: a malloc'd copy.
	std::size_t const length = std::strlen(fileName) + 1;
	Filename = static_cast<char *>(std::malloc(length));
	if (Filename != nullptr) {
		std::memcpy(Filename, fileName, length);
	}
	Loaded = false;
	Data = nullptr;
	Width = 0;
	Height = 0;
	Frames = 0;
	{
		CCFileClass file(Filename);
		if (file.Exists(false)) {
			// The file's 8-byte header lands on Type, Width, Height and
			// Frames.
			file.ReadBytes(static_cast<SHPStruct *>(this), 8);
		}
		// _stricmp(Filename, "NULL.SHP"): the result is not used.
		Type = -1;
		Next = First;
		Prev = nullptr;
		if (First != nullptr) {
			First->Prev = this;
		}
		First = this;
		unknown_20 = 0;
	}
}

// gamemd 0x69E090 SHPStruct::Load()
void SHPStruct::Load()
{
	if (Type != -1) {
		return;
	}
	SHPReference * const self = static_cast<SHPReference *>(this);
	if (self->Loaded) {
		return;
	}
	CCFileClass file(self->Filename);
	void * const data = file.ReadWholeFile();
	if (data != nullptr) {
		self->Data = static_cast<SHPStruct *>(data);
		self->Loaded = true;
	}
}

// gamemd 0x69E580 SHPStruct::GetData()
SHPStruct * SHPStruct::GetData()
{
	if (Type != -1) {
		return this;
	}
	SHPReference * const self = static_cast<SHPReference *>(this);
	if (self->Loaded) {
		return self->Data;
	}
	if (ScratchIndex == self->Index) {
		return ScratchData;
	}
	CCFileClass file(self->Filename);
	if (!file.Exists(false)) {
		ScratchIndex = 0;
		return nullptr;
	}
	int const size = file.GetFileSize();
	if (ScratchData == nullptr) {
		ScratchSize = size > 0x2FFFFF ? size : 0x300000;
		ScratchData = static_cast<SHPStruct *>(::operator new(static_cast<unsigned>(ScratchSize), std::nothrow));
	} else if (ScratchSize < size) {
		// The old block is deleted as a shape (the destructor's steps,
		// inlined in the original: nothing for file data unless its first
		// word reads -1) and a block of exactly the file's size takes its
		// place.
		SHPStruct * const old = ScratchData;
		old->~SHPStruct();
		::operator delete(old);
		ScratchData = static_cast<SHPStruct *>(::operator new(static_cast<unsigned>(size), std::nothrow));
		ScratchSize = size;
	}
	if (ScratchData != nullptr) {
		file.ReadBytes(ScratchData, size);
	}
	ScratchIndex = self->Index;
	return ScratchData;
}

SHPFrame * SHPStruct::FrameHeader(SHPStruct * data, int frame)
{
	// The frame number is compared unsigned: a negative one is out of
	// range.
	if (data == nullptr || static_cast<unsigned>(frame) >= static_cast<unsigned>(static_cast<int>(data->Frames))) {
		return nullptr;
	}
	return reinterpret_cast<SHPFrame *>(reinterpret_cast<unsigned char *>(data) + 8) + frame;
}

// gamemd 0x69E7E0 SHPStruct::GetFrameBounds(RectangleStruct*, int)
RectangleStruct * SHPStruct::GetFrameBounds(RectangleStruct * result, int frame)
{
	SHPFrame const * const header = FrameHeader(GetData(), frame);
	if (header != nullptr) {
		result->X = header->Left;
		result->Y = header->Top;
		result->Width = header->Width;
		result->Height = header->Height;
		return result;
	}
	// The rectangle at 0xB077A0, which nothing writes: all zero.
	*result = RectangleStruct{0, 0, 0, 0};
	return result;
}

// gamemd 0x69E740 SHPStruct::GetPixels(int)
unsigned char * SHPStruct::GetPixels(int frame)
{
	// The steps of Load, inlined in the original.
	Load();
	SHPStruct * const data = GetData();
	SHPFrame const * const header = FrameHeader(data, frame);
	if (header != nullptr && header->Offset != 0) {
		return reinterpret_cast<unsigned char *>(data) + header->Offset;
	}
	return nullptr;
}

// gamemd 0x69E860 SHPStruct::GetColor(ColorStruct*, int)
ColorStruct * SHPStruct::GetColor(ColorStruct * result, int frame)
{
	SHPFrame const * const header = FrameHeader(GetData(), frame);
	if (header != nullptr) {
		*result = header->Color;
		return result;
	}
	result->R = 0;
	result->G = 0;
	result->B = 0;
	return result;
}

// gamemd 0x69E8D0 SHPStruct::HasTransparency(int) (?)
bool SHPStruct::HasTransparency(int frame)
{
	SHPFrame const * const header = FrameHeader(GetData(), frame); // 0x69E580
	return header != nullptr && (header->Flags & 1) != 0;
}

// gamemd 0x69E900 SHPStruct::HasCompression(int)
bool SHPStruct::HasCompression(int frame)
{
	SHPFrame const * const header = FrameHeader(GetData(), frame);
	return header != nullptr && (header->Flags & 2) != 0;
}

// gamemd 0x69E500 SHPStruct::~SHPStruct()
// gamemd 0x69E930 SHPStruct::~SHPStruct() (deleting)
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

// gamemd 0x69E100 SHPStruct::Unload()
void SHPStruct::Unload()
{
	if (Type != -1) {
		return;
	}
	SHPReference * const self = static_cast<SHPReference *>(this);
	if (!self->Loaded) {
		return;
	}
	if (self->Data != nullptr) {
		// The destructor inlined (a reference inside unloaded by a call to
		// this function, unlinked, its name freed), then operator delete.
		SHPStruct * const data = self->Data;
		data->~SHPStruct();
		::operator delete(data); // 0x7C8B3D
	}
	self->Data = nullptr;
	self->Loaded = false;
}

// gamemd 0x69E210 SHPReference::Clear_All() (?)
void SHPReference::Clear_All()
{
	for (SHPReference * reference = First; reference != nullptr; reference = reference->Next) { // 0xB077B0
		reference->Unload(); // inline
	}
	if (ScratchData != nullptr) { // 0xB077B4
		SHPStruct * const scratch = ScratchData;
		scratch->~SHPStruct(); // inline
		::operator delete(scratch);
		ScratchData = nullptr;
		ScratchSize = 0;  // 0xB077B8
		ScratchIndex = 0; // 0xB077BC
	}
}

// gamemd 0x69E180 SHPReference::Delete_All() (?)
void SHPReference::Delete_All()
{
	SHPReference * reference = First; // 0xB077B0
	while (reference != nullptr) {
		SHPReference * const next = reference->Next; // +0x18, read first
		reference->~SHPReference(); // the destructor's steps, inline
		::operator delete(reference); // 0x7C8B3D
		reference = next;
	}
	First = nullptr;
}
