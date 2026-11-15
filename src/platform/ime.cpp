#include "platform/ime.h"

#include <cstring>

namespace Platform {

int (*ImeNotifyHandler)(void * context, unsigned action, unsigned index, unsigned value) = nullptr;
long (*ImeCompositionHandler)(void * context, unsigned index, void * buffer, unsigned length) = nullptr;
int (*MultiByteToWideHandler)(char const * text, int length, WideChar * out, int capacity) = nullptr;
void * (*ImeAssociateHandler)(void * window, void * context) = nullptr;

void * Ime_Associate_Context(void * window, void * context)
{
	return ImeAssociateHandler != nullptr ? ImeAssociateHandler(window, context) : nullptr;
}

int Ime_Notify(void * context, unsigned action, unsigned index, unsigned value)
{
	return ImeNotifyHandler != nullptr ? ImeNotifyHandler(context, action, index, value) : 0;
}

long Ime_Get_Composition_String(void * context, unsigned index, void * buffer, unsigned length)
{
	return ImeCompositionHandler != nullptr ? ImeCompositionHandler(context, index, buffer, length) : 0;
}

int Multi_Byte_To_Wide(char const * text, int length, WideChar * out, int capacity)
{
	if (MultiByteToWideHandler != nullptr) {
		return MultiByteToWideHandler(text, length, out, capacity);
	}
	if (text == nullptr || length == 0 || length < -1) {
		return 0;
	}
	int const count = length == -1 ? static_cast<int>(std::strlen(text)) + 1 : length;
	if (capacity == 0) {
		return count;
	}
	int const written = count < capacity ? count : capacity;
	for (int i = 0; i < written; ++i) {
		out[i] = static_cast<WideChar>(static_cast<unsigned char>(text[i]));
	}
	return count <= capacity ? count : 0;
}

} // namespace Platform
