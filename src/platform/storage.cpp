#include "platform/storage.h"

namespace Platform {

ClassID const PropertySetStorageId{0x0000013A, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const SummaryInformationId{0xF29F85E0, 0x4FF9, 0x1068, {0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9}};

long (*StgOpenStorageHandler)(WideChar const * name, unsigned long mode, Storage ** out) = nullptr;

long Stg_Open_Storage(WideChar const * name, unsigned long mode, Storage ** out)
{
	if (StgOpenStorageHandler != nullptr) {
		return StgOpenStorageHandler(name, mode, out);
	}
	if (out != nullptr) {
		*out = nullptr;
	}
	return StorageFileNotFound;
}

int Wide_To_Multi_Byte(WideChar const * text, int length, char * out, int capacity)
{
	if (text == nullptr || length == 0 || length < -1) {
		return 0;
	}
	int count = length;
	if (length == -1) {
		count = 0;
		while (text[count] != 0) {
			++count;
		}
		++count; // the terminator
	}
	if (capacity == 0) {
		return count;
	}
	int const written = count < capacity ? count : capacity;
	for (int i = 0; i < written; ++i) {
		out[i] = static_cast<char>(text[i] & 0xFF);
	}
	return count <= capacity ? count : 0;
}

} // namespace Platform
