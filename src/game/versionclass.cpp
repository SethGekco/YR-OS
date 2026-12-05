#include "game/versionclass.h"

// The table's bytes at 0x846140: {0x1000, 0}, {0x2000, 1}, {0x10000, 2}.
VersionProtocolEntry const VersionProtocolTable[3] = {
	{0x00001000u, VersionClass::SingleNoCompression},
	{0x00002000u, VersionClass::SingleEventCompression},
	{0x00010000u, VersionClass::MultiEventCompression},
};

// gamemd 0x74F730 VersionClass::VersionClass()
VersionClass::VersionClass()
{
	Version = 0;
	MajorVer = 0;
	MinorVer = 0;
	MinClipVer = 0;
	MaxClipVer = 0;
	// The original clears only the low four bits of the flag word and leaves
	// the rest as it was in memory.
	VersionInit = 0;
	MajorInit = 0;
	MinorInit = 0;
	TextInit = 0;
	VersionText[0] = 0;
	VersionName[0] = 0;
}

// The vtable store is the compiler's; nothing else happens.
// gamemd 0x4E7DE0 VersionClass::~VersionClass()
// gamemd 0x4E8270 VersionClass::~VersionClass() (deleting)
VersionClass::~VersionClass() = default;

// gamemd 0x74FD20 VersionClass::Version_Protocol(unsigned version)
int VersionClass::Version_Protocol(unsigned version)
{
	// Walks the table from the last row to the first.
	for (int i = 2; i >= 0; --i) {
		if (VersionProtocolTable[i].Version <= version) {
			return VersionProtocolTable[i].Protocol;
		}
	}
	// Below every row: the last row's protocol.
	return VersionProtocolTable[2].Protocol;
}

// gamemd 0x74FD50 VersionClass::Init_Clipping()
void VersionClass::Init_Clipping()
{
	MinClipVer = 0x20000;
	MaxClipVer = 0x20000;
}

// gamemd 0x74FD60 VersionClass::Clip_Version(unsigned minver, unsigned maxver)
unsigned VersionClass::Clip_Version(unsigned minver, unsigned maxver)
{
	if (MaxClipVer < minver) {
		return 0xFFFFFFFFu;
	}
	if (maxver < MinClipVer) {
		return 0;
	}
	if (MinClipVer < minver) {
		MinClipVer = minver;
	}
	if (maxver < MaxClipVer) {
		MaxClipVer = maxver;
	}
	return MaxClipVer;
}

// gamemd 0x74FDA0 VersionClass::Min_Version()
unsigned VersionClass::Min_Version()
{
	return 0x20000;
}

// gamemd 0x74FDB0 VersionClass::Max_Version()
unsigned VersionClass::Max_Version()
{
	return 0x20000;
}

#include "file/rawfileclass.h"

#include <cstring>

namespace {

// The body Read_Text_String and its callers share (inlined in each of
// them): VERSION.TXT into `text` (16 bytes), the carriage returns cut.
void ReadVersionText(char * text)
{
	RawFileClass file("VERSION.TXT");
	if (!file.Exists(false)) {
		text[0] = '\0';
	} else {
		file.ReadBytes(text, 0x10);
		text[0x0F] = '\0';
		while (std::strlen(text) != 0 && text[std::strlen(text) - 1] == '\r') {
			text[std::strlen(text) - 1] = '\0';
		}
	}
}

} // namespace

// gamemd 0x74FC80 VersionClass::Read_Text_String()
void VersionClass::Read_Text_String()
{
	ReadVersionText(VersionText);
}

// gamemd 0x74F960 VersionClass::Major_Version()
unsigned short VersionClass::Major_Version()
{
	if (!TextInit) {
		ReadVersionText(VersionText);
		TextInit = 1;
	}
	if (MajorInit) {
		return MajorVer;
	}
	MajorVer = 1;
	MajorInit = 1;
	return 1;
}

// gamemd 0x74FA20 VersionClass::Minor_Version()
unsigned short VersionClass::Minor_Version()
{
	if (!TextInit) {
		ReadVersionText(VersionText);
		TextInit = 1;
	}
	if (MinorInit) {
		return MinorVer;
	}
	MinorVer = 1;
	MinorInit = 1;
	return 1;
}

// gamemd 0x74F760 VersionClass::Version_Number()
unsigned VersionClass::Version_Number()
{
	if (!TextInit) {
		ReadVersionText(VersionText);
		TextInit = 1;
	}
	if (VersionInit) {
		return Version;
	}
	// Major_Version and Minor_Version inlined, each with the text read
	// again should TextInit be clear (it cannot be here).
	unsigned major;
	if (!MajorInit) {
		MajorVer = 1;
		MajorInit = 1;
		major = 1;
	} else {
		major = MajorVer;
	}
	unsigned minor;
	if (!MinorInit) {
		minor = 1;
		MinorVer = 1;
		MinorInit = 1;
	} else {
		minor = MinorVer;
	}
	Version = (major << 16) | minor;
	VersionInit = 1;
	return Version;
}

#include <cstdio>

// gamemd 0x4E7DC0 VersionClass::Instance initializer (?)
VersionClass VersionClass::Instance; // 0xA8ECE0

// gamemd 0x74FAE0 VersionClass::Version_Name()
char const * VersionClass::Version_Name()
{
	// Minor_Version on this object, inlined.
	if (!TextInit) {
		ReadVersionText(VersionText);
		TextInit = 1;
	}
	unsigned short minor;
	if (!MinorInit) {
		MinorVer = 1;
		MinorInit = 1;
		minor = 1;
	} else {
		minor = MinorVer;
	}
	// Major_Version on the global instance (0xA8ECE0), inlined.
	VersionClass & global = Instance;
	if (!global.TextInit) {
		ReadVersionText(global.VersionText);
		global.TextInit = 1;
	}
	unsigned short major;
	if (!global.MajorInit) {
		global.MajorVer = 1;
		global.MajorInit = 1;
		major = 1;
	} else {
		major = global.MajorVer;
	}
	// sprintf (0x7C8EF4) with "%d.%3.3d" (0x846368).
	std::sprintf(VersionName, "%d.%3.3d", static_cast<int>(major), static_cast<int>(minor));
	return VersionName;
}

#include "platform/versionresource.h"

#include <cstring>

namespace {

// 0x846158: the answer, "zzz" until a version resource gives one.
char ProductVersionText[0x200] = "zzz";
// 0x846358: the resource is still to be read (1 in the image).
bool ProductVersionUnread = true;

} // namespace

// gamemd 0x74FDC0 Product_Version_Text() (?)
char const * Product_Version_Text()
{
	if (!ProductVersionUnread) {
		return ProductVersionText;
	}
	ProductVersionUnread = false;
	// GetModuleFileNameA (0x104 bytes), GetFileVersionInfoSizeA (a size
	// above 0), operator new, GetFileVersionInfoA: the shim's Found.
	Platform::VersionResource resource;
	Platform::Get_Version_Resource(&resource);
	if (!resource.Found || !resource.HasTranslation) { // "\VarFileInfo\Translation" (0x84639C), a length of 0
		return ProductVersionText;
	}
	// sprintf (0x7C8EF4) with 0x846374: the language and code page in
	// decimal (%04d), where the resource's sub-blocks name them in hex: a
	// usual resource ("040904b0") is not found and the text stays "zzz"
	// (kept).
	char subBlock[128];
	std::snprintf(subBlock, sizeof subBlock, "\\StringFileInfo\\%04d%04d\\ProductVersion",
		static_cast<int>(resource.Language), static_cast<int>(resource.CodePage));
	char const * const value = resource.Find(subBlock); // VerQueryValueA, a length of 0 for none
	if (value != nullptr) {
		// strcpy in line without a bound (0x200 bytes are there): cut to
		// the buffer here.
		std::strncpy(ProductVersionText, value, sizeof ProductVersionText - 1);
		ProductVersionText[sizeof ProductVersionText - 1] = '\0';
	}
	// The data freed (0x7C8B3D).
	return ProductVersionText;
}
