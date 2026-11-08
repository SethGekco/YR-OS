#include "graphics/zbuffer.h"

#include "graphics/surface.h"

// gamemd 0x7BD130 ZBuffer::GetBuffer(int x, int y)
void * ZBuffer::GetBuffer(int x, int y)
{
	// Locked only to learn the address; the pointer is used after Unlock().
	char * pixel = static_cast<char *>(this->Surface->Lock(x, y));
	this->Surface->Unlock();
	char * depth = pixel + BufferOffset;
	// Unsigned address compare in the original.
	if (reinterpret_cast<unsigned long>(depth) >= reinterpret_cast<unsigned long>(BufferTail)) {
		depth -= BufferSize;
	}
	return depth;
}
