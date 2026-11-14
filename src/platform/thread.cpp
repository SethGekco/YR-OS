#include "platform/thread.h"

namespace Platform {

void * (*ThreadCreateHandler)(unsigned stackSize, unsigned (*routine)(void *), void * parameter, unsigned flags,
	unsigned * threadId) = nullptr;
int (*ThreadPriorityHandler)(void * thread, int priority) = nullptr;
unsigned (*ThreadWaitHandler)(void * thread, unsigned milliseconds) = nullptr;
int (*ThreadCloseHandler)(void * thread) = nullptr;

void * Thread_Create(unsigned stackSize, unsigned (*routine)(void *), void * parameter, unsigned flags,
	unsigned * threadId)
{
	return ThreadCreateHandler != nullptr ? ThreadCreateHandler(stackSize, routine, parameter, flags, threadId) : nullptr;
}

int Thread_SetPriority(void * thread, int priority)
{
	return ThreadPriorityHandler != nullptr ? ThreadPriorityHandler(thread, priority) : 1;
}

unsigned Thread_Wait(void * thread, unsigned milliseconds)
{
	return ThreadWaitHandler != nullptr ? ThreadWaitHandler(thread, milliseconds) : 0;
}

int Thread_Close(void * thread)
{
	return ThreadCloseHandler != nullptr ? ThreadCloseHandler(thread) : 1;
}

} // namespace Platform
