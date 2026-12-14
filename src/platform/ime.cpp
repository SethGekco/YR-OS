#include "platform/ime.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <imm.h>
#endif

#include <cstdint>
#include <cstring>

namespace Platform {

int (*ImeNotifyHandler)(void * context, unsigned action, unsigned index, unsigned value) = nullptr;
long (*ImeCompositionHandler)(void * context, unsigned index, void * buffer, unsigned length) = nullptr;
int (*MultiByteToWideHandler)(char const * text, int length, WideChar * out, int capacity) = nullptr;
void * (*ImeAssociateHandler)(void * window, void * context) = nullptr;

void * Ime_Associate_Context(void * window, void * context)
{
	if (ImeAssociateHandler != nullptr) {
		return ImeAssociateHandler(window, context);
	}
#ifdef _WIN32
	return reinterpret_cast<void *>(::ImmAssociateContext(static_cast<HWND>(window), reinterpret_cast<HIMC>(context))); // 0x7C8A1C
#else
	return nullptr;
#endif
}

int Ime_Notify(void * context, unsigned action, unsigned index, unsigned value)
{
	if (ImeNotifyHandler != nullptr) {
		return ImeNotifyHandler(context, action, index, value);
	}
#ifdef _WIN32
	return ::ImmNotifyIME(reinterpret_cast<HIMC>(context), action, index, value); // 0x7C8A28
#else
	return 0;
#endif
}

long Ime_Get_Composition_String(void * context, unsigned index, void * buffer, unsigned length)
{
	if (ImeCompositionHandler != nullptr) {
		return ImeCompositionHandler(context, index, buffer, length);
	}
#ifdef _WIN32
	return ::ImmGetCompositionStringA(reinterpret_cast<HIMC>(context), index, buffer, length); // 0x7C8A34
#else
	return 0;
#endif
}

WideChar (*TypedCharHandler)(unsigned char) = nullptr;

WideChar Typed_Char_To_Wide(unsigned char byte)
{
	if (TypedCharHandler != nullptr) {
		return TypedCharHandler(byte);
	}
#ifdef _WIN32
	HKL const layout = ::GetKeyboardLayout(0);
	LANGID const language = LOWORD(reinterpret_cast<std::uintptr_t>(layout));
	char number[8] = {};
	UINT page = CP_ACP;
	if (::GetLocaleInfoA(MAKELCID(language, SORT_DEFAULT), LOCALE_IDEFAULTANSICODEPAGE, number, sizeof(number)) > 0) {
		unsigned long const asked = std::strtoul(number, nullptr, 10);
		if (asked != 0) {
			page = static_cast<UINT>(asked);
		}
	}
	char const text = static_cast<char>(byte);
	WCHAR wide = 0;
	if (::MultiByteToWideChar(page, 0, &text, 1, &wide, 1) == 1) {
		return static_cast<WideChar>(wide);
	}
#endif
	return static_cast<WideChar>(byte);
}

int Multi_Byte_To_Wide(char const * text, int length, WideChar * out, int capacity)
{
	if (MultiByteToWideHandler != nullptr) {
		return MultiByteToWideHandler(text, length, out, capacity);
	}
#ifdef _WIN32
	static_assert(sizeof(WideChar) == sizeof(WCHAR), "a UTF-16 unit");
	return ::MultiByteToWideChar(CP_ACP, 0, text, length, reinterpret_cast<WCHAR *>(out), capacity); // 0x7E11C4
#else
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
#endif
}

} // namespace Platform
