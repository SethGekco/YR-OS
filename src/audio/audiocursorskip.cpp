// AudioBufferCursorTag::SkipPiece (wave 18, lower range).

#include "audio/audiobuffer.h"

// gamemd 0x4092F0 AudioBufferCursorTag::SkipPiece() (?)
int AudioBufferCursorTag::SkipPiece()
{
	Advance(0); // 0x4091C0, the bytes in EDX
	if (Run != 0) { // +0x08
		Advance(Run);
	}
	return static_cast<int>(0x80040000u);
}
