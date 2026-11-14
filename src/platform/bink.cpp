// The Bink library shim (see platform/bink.h): each call goes to its
// handler, or answers what Bink answers without a movie.
#include "platform/bink.h"

namespace Platform {

BinkMovie * (*BinkOpenHandler)(void const *, unsigned) = nullptr;
void (*BinkCloseHandler)(BinkMovie *) = nullptr;
char const * (*BinkGetErrorHandler)() = nullptr;
void * (*BinkOpenDirectSoundHandler)(unsigned long) = nullptr;
int (*BinkSetSoundSystemHandler)(void * (*)(unsigned long), unsigned long) = nullptr;
void (*BinkSetVolumeHandler)(BinkMovie *, int) = nullptr;
int (*BinkDDSurfaceTypeHandler)(void *) = nullptr;
void (*BinkGotoHandler)(BinkMovie *, unsigned, int) = nullptr;
int (*BinkPauseHandler)(BinkMovie *, int) = nullptr;
void (*BinkNextFrameHandler)(BinkMovie *) = nullptr;
int (*BinkCopyToBufferHandler)(BinkMovie *, void *, int, unsigned, unsigned, unsigned, unsigned) = nullptr;
int (*BinkDoFrameHandler)(BinkMovie *) = nullptr;
int (*BinkWaitHandler)(BinkMovie *) = nullptr;

BinkMovie * Bink_Open(void const * source, unsigned flags)
{
	return BinkOpenHandler != nullptr ? BinkOpenHandler(source, flags) : nullptr;
}

void Bink_Close(BinkMovie * movie)
{
	if (BinkCloseHandler != nullptr) {
		BinkCloseHandler(movie);
	}
}

char const * Bink_Get_Error()
{
	return BinkGetErrorHandler != nullptr ? BinkGetErrorHandler() : "no movie";
}

void * Bink_Open_Direct_Sound(unsigned long param)
{
	return BinkOpenDirectSoundHandler != nullptr ? BinkOpenDirectSoundHandler(param) : nullptr;
}

int Bink_Set_Sound_System(void * (*open)(unsigned long), unsigned long param)
{
	return BinkSetSoundSystemHandler != nullptr ? BinkSetSoundSystemHandler(open, param) : 0;
}

void Bink_Set_Volume(BinkMovie * movie, int volume)
{
	if (BinkSetVolumeHandler != nullptr) {
		BinkSetVolumeHandler(movie, volume);
	}
}

int Bink_DD_Surface_Type(void * surface)
{
	return BinkDDSurfaceTypeHandler != nullptr ? BinkDDSurfaceTypeHandler(surface) : -1;
}

void Bink_Goto(BinkMovie * movie, unsigned frame, int flags)
{
	if (BinkGotoHandler != nullptr) {
		BinkGotoHandler(movie, frame, flags);
	}
}

int Bink_Pause(BinkMovie * movie, int pause)
{
	return BinkPauseHandler != nullptr ? BinkPauseHandler(movie, pause) : 0;
}

void Bink_Next_Frame(BinkMovie * movie)
{
	if (BinkNextFrameHandler != nullptr) {
		BinkNextFrameHandler(movie);
	}
}

int Bink_Copy_To_Buffer(BinkMovie * movie, void * dest, int pitch, unsigned height, unsigned x, unsigned y,
	unsigned flags)
{
	return BinkCopyToBufferHandler != nullptr ? BinkCopyToBufferHandler(movie, dest, pitch, height, x, y, flags) : 0;
}

int Bink_Do_Frame(BinkMovie * movie)
{
	return BinkDoFrameHandler != nullptr ? BinkDoFrameHandler(movie) : 0;
}

int Bink_Wait(BinkMovie * movie)
{
	return BinkWaitHandler != nullptr ? BinkWaitHandler(movie) : 0;
}

} // namespace Platform
