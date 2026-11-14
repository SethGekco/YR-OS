#include "platform/thread.h"

namespace Platform {

unsigned (*ThreadWaitHandler)(void * thread, unsigned milliseconds) = nullptr;
int (*ThreadCloseHandler)(void * thread) = nullptr;

unsigned Thread_Wait(void * thread, unsigned milliseconds)
{
	return ThreadWaitHandler != nullptr ? ThreadWaitHandler(thread, milliseconds) : 0;
}

int Thread_Close(void * thread)
{
	return ThreadCloseHandler != nullptr ? ThreadCloseHandler(thread) : 1;
}

} // namespace Platform
