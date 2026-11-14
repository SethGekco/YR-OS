#include "platform/storage.h"

#include <chrono>

namespace Platform {

ClassID const UnknownId{0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const StreamId{0x0000000C, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const PersistStreamId{0x00000109, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const PropertySetStorageId{0x0000013A, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const SummaryInformationId{0xF29F85E0, 0x4FF9, 0x1068, {0xAB, 0x91, 0x08, 0x00, 0x2B, 0x27, 0xB3, 0xD9}};

long (*StgOpenStorageHandler)(WideChar const * name, unsigned long mode, Storage ** out) = nullptr;
long (*StgCreateDocfileHandler)(WideChar const * name, unsigned long mode, Storage ** out) = nullptr;
void (*FileTimeNowHandler)(unsigned * time) = nullptr;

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

long Stg_Create_Docfile(WideChar const * name, unsigned long mode, Storage ** out)
{
	if (StgCreateDocfileHandler != nullptr) {
		return StgCreateDocfileHandler(name, mode, out);
	}
	if (out != nullptr) {
		*out = nullptr;
	}
	return StoragePathNotFound;
}

long File_Time_Now(unsigned * time)
{
	if (FileTimeNowHandler != nullptr) {
		FileTimeNowHandler(time);
		return StorageOk;
	}
	// 100 ns steps from 1601-01-01 to 1970-01-01, then the host's clock.
	using Ticks = std::chrono::duration<long long, std::ratio<1, 10000000>>;
	long long const since1970 =
		std::chrono::duration_cast<Ticks>(std::chrono::system_clock::now().time_since_epoch()).count();
	unsigned long long const value = static_cast<unsigned long long>(since1970) + 116444736000000000ull;
	time[0] = static_cast<unsigned>(value);
	time[1] = static_cast<unsigned>(value >> 32);
	return StorageOk;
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
