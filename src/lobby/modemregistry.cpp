// The modem descriptions in the registry (lobby/modemregistry.h), wave 22a.

#include "lobby/modemregistry.h"

#include "ipx/nullmodemclass.h"
#include "lobby/registrykeys.h"
#include "platform/osversion.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <string>

namespace {

constexpr unsigned KeyRead = 0x20019; // KEY_READ

void * Local_Machine()
{
	return RegistryKeys::Root(RegistryKeys::LocalMachine); // HKEY_LOCAL_MACHINE, 0x80000002
}

// A value's bytes in a new block (operator new 0x7C8E17) of `size` + 1
// bytes: the executable copies `size` bytes and leaves the last byte as
// the heap gave it, as here (FIX ModemRegistryValueByte, see Construct:
// 0; a REG_SZ value carries its own NUL, so the text is the same).
char * Copy_Value(unsigned char const * data, unsigned size)
{
	char * const block = static_cast<char *>(::operator new(size + 1));
	std::memcpy(block, data, size);
	if constexpr (Fixes::Enabled) {
		block[size] = 0;
	}
	return block;
}

// The executable's inline strcat onto `to`: the length and NUL found
// first, then the bytes copied forward (the source may lie past the end
// of `to`, in the same frame).
void Append(char * to, char const * text)
{
	to += std::strlen(to);
	std::size_t const size = std::strlen(text) + 1;
	for (std::size_t i = 0; i < size; ++i) {
		to[i] = text[i];
	}
}

// strcpy of `text` into a new block of its length + 1 (operator new).
char * Copy_Text(char const * text)
{
	std::size_t const size = std::strlen(text) + 1;
	char * const block = static_cast<char *>(::operator new(size));
	std::memcpy(block, text, size);
	return block;
}

// The executable's inline strcmp (a byte compare).
bool Same(char const * left, char const * right)
{
	return std::strcmp(left, right) == 0;
}

} // namespace

// gamemd 0x7741C0 ModemRegistry::Open_Subkey(void *, char const *, bool) (?)
void * ModemRegistry::Open_Subkey(void * key, char const * name, bool close)
{
	char className[0x400]; // the executable's 1,024-byte class buffer for RegQueryInfoKeyA
	unsigned classSize = 0x400;
	unsigned subKeys = 0;
	unsigned longestName = 0;
	unsigned longestClass = 0;
	if (RegistryKeys::Query_Info_Key(key, className, &classSize, &subKeys, &longestName, &longestClass) != 0) {
		return nullptr; // quirk kept: `key` is not closed here, whatever `close` says
	}
	unsigned const nameRoom = longestName + 0x10;
	char * const subName = static_cast<char *>(::operator new(nameRoom)); // 0x7C8E17
	char * const subClass = static_cast<char *>(::operator new(longestClass + 1));
	for (unsigned index = 0; index < subKeys; ++index) {
		*subName = 0;
		unsigned nameSize = nameRoom;
		// Quirk kept: the class size is `longestClass`, overwritten by each
		// enumeration and never restored. The answer is not checked (a
		// failed enumeration leaves the empty name).
		RegistryKeys::Enum_Key(key, index, subName, &nameSize, subClass, &longestClass);
		if (Platform_Stricmp(name, subName) == 0) { // _stricmp 0x7C8D20
			void * opened = nullptr;
			if (RegistryKeys::Open_Key(key, subName, KeyRead, &opened) == 0) {
				if (close) {
					RegistryKeys::Close_Key(key);
				}
				::operator delete(subName); // 0x7C8B3D
				::operator delete(subClass);
				return opened;
			}
		}
	}
	if (close) {
		RegistryKeys::Close_Key(key);
	}
	::operator delete(subName);
	::operator delete(subClass);
	return nullptr;
}

// gamemd 0x774310 ModemRegistry::Friendly_Name(char *, int) (?)
bool ModemRegistry::Friendly_Name(char * buffer, int size)
{
	unsigned char data[0x100];
	unsigned length = 0x100;
	void * key = Open_Subkey(Local_Machine(), "Enum", false); // 0x7741C0; 0x82CD38
	if (key == nullptr) {
		return false;
	}
	key = Open_Subkey(key, "Root", true); // 0x8497D4
	if (key == nullptr) {
		return false;
	}
	key = Open_Subkey(key, "Modem", true); // 0x82CECC
	if (key == nullptr) {
		return false;
	}
	key = Open_Subkey(key, "0000", true); // 0x8497CC
	if (key == nullptr) {
		return false;
	}
	if (RegistryKeys::Query_Value(key, "FriendlyName", nullptr, data, &length) != 0) { // 0x7E1008; 0x8497BC
		RegistryKeys::Close_Key(key); // 0x7E1004
		return false;
	}
	RegistryKeys::Close_Key(key);
	// The smaller as signed ints (jge); a negative `size` would be copied as
	// a huge unsigned count (rep movs), as the executable does.
	int const count = size < static_cast<int>(length) ? size : static_cast<int>(length);
	std::memcpy(buffer, data, static_cast<unsigned>(count)); // rep movsd, rep movsb
	return true;
}

// gamemd 0x5BB580 ModemRegistry::Find_Key_With_Value(void *, char const *, char const *) (?)
void * ModemRegistry::Find_Key_With_Value(void * key, char const * valueName, char const * value)
{
	char * const subName = static_cast<char *>(::operator new(0x100)); // 0x7C8E17
	unsigned char * const data = static_cast<unsigned char *>(::operator new(0x101));
	data[0x100] = 0; // not in the executable: the compare below stays inside the block
	for (unsigned index = 0;; ++index) {
		unsigned nameSize = 0x100;
		if (RegistryKeys::Enum_Key(key, index, subName, &nameSize, nullptr, nullptr) != 0) { // RegEnumKeyExA
			::operator delete(subName); // 0x7C8B3D
			::operator delete(data);
			return nullptr;
		}
		void * const sub = Open_Subkey(key, subName, false); // 0x7741C0
		if (sub == nullptr) {
			continue;
		}
		unsigned type = 0;
		unsigned size = 0x100;
		if (RegistryKeys::Query_Value(sub, valueName, &type, data, &size) == 0 && type == RegistryKeys::String
			&& Same(reinterpret_cast<char const *>(data), value)) {
			::operator delete(subName);
			::operator delete(data);
			return sub; // left open
		}
		void * const found = Find_Key_With_Value(sub, valueName, value);
		RegistryKeys::Close_Key(sub);
		if (found != nullptr) {
			::operator delete(subName);
			::operator delete(data);
			return found;
		}
	}
}

// gamemd 0x5BB6E0 ModemRegistryEntry::ModemRegistryEntry(int) (?)
// Every string cleared, then the modem's key found: on Windows 95/98/Me
// (OSVersionClass IsWin9x, 0x887624) the key NNNN (the index, "%04d")
// below System\CurrentControlSet\Services\Class\Modem; on NT the first class key
// under System\CurrentControlSet\Control\Class whose value Class is
// "Modem" (ignoring case), then its NNNN. Its value Model is the Name;
// AttachedTo (on NT also PnPAttachedTo) the Port, else the Port is a copy
// of the Name and the modem is a plug-and-play one; its subkey Settings
// gives ErrorControl_On, ErrorControl_Off, Compression_On,
// Compression_Off and FlowControl_Hard (each only when there). A
// plug-and-play modem's port is then looked for below HKLM\Enum: the key
// whose Driver is "Modem\NNNN" gives PORTNAME as the Port; without one, a
// Port that is the Name drops both (the modem has no port). Every string
// is a block of operator new, as the destructor 0x5BBEE0 frees them. Each
// step that fails ends the reading. The debug prints are compiled out.
// Quirks kept: the handles of the class keys looked at, of the Modem
// class key and of the key Driver was found in are never closed.
// The index text is written into 8 bytes unbounded (FIX
// ModemRegistryIndexBound); the key paths are built in a 256-byte buffer
// that a class name past about 210 characters overruns into the name's
// buffer after it (FIX ModemRegistryPathBound: built whole).
ModemRegistryEntry * ModemRegistry::Construct(ModemRegistryEntry * self, int index)
{
	self->Name = nullptr;            // +0x00
	self->Port = nullptr;            // +0x04
	self->ErrorControlOn = nullptr;  // +0x08
	self->ErrorControlOff = nullptr; // +0x0C
	self->CompressionOn = nullptr;   // +0x10
	self->CompressionOff = nullptr;  // +0x14
	self->FlowControlHard = nullptr; // +0x18
	// FIX ModemRegistryIndexBound: the executable's wsprintfA of the index
	// into its 8 bytes has no bound; this cuts it there.
	// FIX ModemRegistryPathBound: the executable builds the class keys'
	// paths in a 256-byte buffer, overrun by a class name past about 210
	// characters into the name's buffer after it; this builds them whole.
	// FIX ModemRegistryValueByte: the executable leaves the byte after a
	// value's copy as the heap gave it (garbage C++ cannot reproduce); this
	// zeroes it.
	char number[8];
	if constexpr (Fixes::Enabled) {
		std::snprintf(number, sizeof number, "%04d", index); // wsprintfA 0x82CFEC
	} else {
		std::sprintf(number, "%04d", index); // wsprintfA 0x82CFEC, unbounded
	}
	bool const win9x = OSVersionClass::Instance.IsWin9x; // +0x8C
	void * key = nullptr;
	if (win9x) {
		void * modems = nullptr;
		if (RegistryKeys::Open_Key(Local_Machine(), "System\\CurrentControlSet\\Services\\Class\\Modem", KeyRead,
				&modems) != 0) { // 0x82CFBC
			return self;
		}
		// The class key's handle is lost here (never closed).
		if (RegistryKeys::Open_Key(modems, number, KeyRead, &key) != 0) {
			// "Unable to find System\CurrentControlSet\Services\Class\Modem in registry"
			return self;
		}
	} else {
		void * classes = nullptr;
		if (RegistryKeys::Open_Key(Local_Machine(), "System\\CurrentControlSet\\Control\\Class", KeyRead, &classes)
			!= 0) { // 0x82CF48
			// "Unable to find System\CurrentControlSet\Control\Class in registry"
			return self;
		}
		// The executable's frame: the path buffer, the key's name and its
		// class name, 256 bytes each, one after the other.
		char frame[0x300];
		char * const pathBuffer = frame;
		char * const name = frame + 0x100;
		char * const className = frame + 0x200;
		unsigned nameSize = 0x100;
		unsigned classSize = 0x100;
		unsigned classIndex = 0;
		if (RegistryKeys::Enum_Key(classes, classIndex, name, &nameSize, className, &classSize) != 0) {
			return self;
		}
		char const * const prefix = "System\\CurrentControlSet\\Control\\Class\\"; // 0x82CEDC
		for (;;) {
			std::string const whole = std::string(prefix) + name;
			char const * path = whole.c_str();
			if constexpr (!Fixes::Enabled) {
				std::strcpy(pathBuffer, prefix); // inline strcpy and strcat
				Append(pathBuffer, name);
				path = pathBuffer;
			}
			void * kind = nullptr;
			if (RegistryKeys::Open_Key(Local_Machine(), path, KeyRead, &kind) == 0) {
				unsigned char data[0x101] = {};
				unsigned size = 0x100;
				if (RegistryKeys::Query_Value(kind, "Class", nullptr, data, &size) == 0
					&& Platform_Stricmp(reinterpret_cast<char const *>(data), "Modem") == 0) { // _stricmp 0x7C8D20
					std::string const modemWhole = std::string(prefix) + name + "\\" + number; // 0x815E74
					char const * modem = modemWhole.c_str();
					if constexpr (!Fixes::Enabled) {
						std::strcpy(pathBuffer, prefix);
						Append(pathBuffer, name);
						Append(pathBuffer, "\\");
						Append(pathBuffer, number);
						modem = pathBuffer;
					}
					if (RegistryKeys::Open_Key(Local_Machine(), modem, KeyRead, &key) != 0) {
						return self;
					}
					break;
				}
			}
			++classIndex;
			nameSize = 0x100;
			classSize = 0x100;
			if (RegistryKeys::Enum_Key(classes, classIndex, name, &nameSize, className, &classSize) != 0) {
				return self;
			}
		}
	}
	unsigned char data[0x100];
	unsigned size = 0x100;
	if (RegistryKeys::Query_Value(key, "Model", nullptr, data, &size) == 0) {
		self->Name = Copy_Value(data, size);
		// "Modem name is %s"
		bool plugAndPlay = false;
		size = 0x100;
		bool attached = RegistryKeys::Query_Value(key, "AttachedTo", nullptr, data, &size) == 0;
		if (!attached) {
			size = 0x100;
			attached = !win9x && RegistryKeys::Query_Value(key, "PnPAttachedTo", nullptr, data, &size) == 0;
		}
		if (attached) {
			self->Port = Copy_Value(data, size);
		} else {
			plugAndPlay = true;
			self->Port = Copy_Text(self->Name);
		}
		// "Modem attached to %s"
		key = Open_Subkey(key, "Settings", true); // 0x7741C0; the modem's key closed
		if (key == nullptr) {
			return self;
		}
		char * ModemRegistryEntry::* const fields[5] = {&ModemRegistryEntry::ErrorControlOn,
			&ModemRegistryEntry::ErrorControlOff, &ModemRegistryEntry::CompressionOn,
			&ModemRegistryEntry::CompressionOff, &ModemRegistryEntry::FlowControlHard};
		char const * const names[5] = {"ErrorControl_On", "ErrorControl_Off", "Compression_On", "Compression_Off",
			"FlowControl_Hard"};
		for (int i = 0; i < 5; ++i) {
			size = 0x100;
			if (RegistryKeys::Query_Value(key, names[i], nullptr, data, &size) == 0) {
				self->*fields[i] = Copy_Value(data, size);
				// "Modem ... string: %s"
			}
		}
		RegistryKeys::Close_Key(key);
		if (!plugAndPlay) {
			return self;
		}
		char driver[0x100] = "Modem\\"; // 0x82CD40, the rest zeroed
		std::strcat(driver, number); // the 8 bytes of the index text at most
		key = Open_Subkey(Local_Machine(), "Enum", false); // 0x7741C0
		if (key == nullptr) {
			return self;
		}
		void * const found = Find_Key_With_Value(key, "Driver", driver); // 0x5BB580
		if (found == nullptr) {
			if (self->Port != nullptr && self->Name != nullptr && Same(self->Name, self->Port)) {
				// "Failed to find port for device %s"
				::operator delete(self->Name); // 0x7C8B3D
				self->Name = nullptr;
				::operator delete(self->Port);
				self->Port = nullptr;
			}
		} else {
			size = 0x100;
			if (RegistryKeys::Query_Value(found, "PORTNAME", nullptr, data, &size) == 0) {
				if (self->Port != nullptr) {
					::operator delete(self->Port);
				}
				self->Port = Copy_Value(data, size);
				// "PNP Modem attached to %s"
			}
		}
	}
	RegistryKeys::Close_Key(key);
	return self;
}
