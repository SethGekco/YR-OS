#include "file/loaduncompress.h"

#include "file/fileclass.h"
#include "movie/lcw.h"

#include <cstring>

// gamemd 0x5584F0 Uncompress_Data(void const *, void *) (?)
unsigned Uncompress_Data(void const * source, void * dest)
{
	if (source == nullptr || dest == nullptr) {
		return 0;
	}
	CompHeader header;
	std::memcpy(&header, source, sizeof(header));
	unsigned const size = header.Size; // +0x02
	unsigned char const * const data = static_cast<unsigned char const *>(source) + header.Skip + 8; // +0x06, sign-extended
	if (header.Method == 3) {
		return size;
	}
	if (header.Method == 4) {
		// Modelling: the executable's LCW_Uncomp trusts the stream and
		// never reads its size word; the stream's length is not known
		// here either, so it is given as unbounded, the room as Size.
		LCW_Uncomp(data, 0x7FFFFFFF, dest, static_cast<int>(size)); // 0x551C60
		return size;
	}
	std::memcpy(dest, data, size); // 0x7CA090
	return size;
}

// gamemd 0x4A3A10 Load_Uncompress(FileClass &, LoadBuffer &, LoadBuffer &, void *) (?)
unsigned Load_Uncompress(FileClass & file, LoadBuffer & uncomp, LoadBuffer & dest, void * reserved)
{
	void * const destData = dest.Data; // +0x00, read first
	unsigned char * where = static_cast<unsigned char *>(uncomp.Data);
	bool opened = false;
	if (!file.HasHandle()) { // slot 6
		if (!file.Open(FileAccessMode::Read)) { // slot 7
			return 0;
		}
		opened = true;
	}
	unsigned short length = 0;
	file.ReadBytes(&length, 2); // slot 9
	CompHeader header{};
	file.ReadBytes(&header, 8);
	// Only the low 16 bits of the length count (the executable's word has
	// two uninitialized bytes above it).
	length = static_cast<unsigned short>(length - 8);
	if (header.Skip != 0) {
		length = static_cast<unsigned short>(length - header.Skip);
		if (reserved != nullptr) {
			file.ReadBytes(reserved, header.Skip); // sign-extended
		} else {
			file.Seek(header.Skip, FileSeekMode::Current); // slot 10
		}
		header.Skip = 0;
	}
	if (uncomp.Data == dest.Data) {
		// In place: the packed data at the end of the block.
		where = where + (uncomp.Size - length) - 8; // +0x04
	}
	std::memmove(where, &header, 8); // 0x7CA090
	file.ReadBytes(where + 8, length);
	unsigned const size = Uncompress_Data(where, destData); // 0x5584F0
	if (opened) {
		file.Close(); // slot 13
	}
	return size & 0xFFFF;
}

// gamemd 0x4A3B80 Load_Uncompress_Pages(FileClass &, LoadBuffer &, LoadBuffer &, void *, int) (?)
int Load_Uncompress_Pages(FileClass & file, LoadBuffer & uncomp, LoadBuffer & dest, void * reserved, int unused)
{
	(void)unused;
	return static_cast<int>(Load_Uncompress(file, uncomp, dest, reserved)) / 8000; // 0x4A3A10
}
