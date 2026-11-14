#include "platform/com.h"

#include "locomotion/locomotionclass.h"

#include <cstring>
#include <vector>

namespace {

struct Registration
{
	ClassID Id;
	Platform_ComCreator Creator;
};

std::vector<Registration> & Registrations()
{
	static std::vector<Registration> list;
	return list;
}

} // namespace

bool Platform_SameId(ClassID const & left, ClassID const & right)
{
	return left.Data1 == right.Data1 && left.Data2 == right.Data2 && left.Data3 == right.Data3
		&& std::memcmp(left.Data4, right.Data4, sizeof left.Data4) == 0;
}

void Platform_RegisterComClass(ClassID const & classId, Platform_ComCreator creator)
{
	for (Registration & entry : Registrations()) {
		if (Platform_SameId(entry.Id, classId)) {
			entry.Creator = creator;
			return;
		}
	}
	Registrations().push_back(Registration{classId, creator});
}

void Platform_ClearComClasses()
{
	Registrations().clear();
}

long Platform_CoCreateInstance(ClassID const & classId, void * outer, unsigned /*context*/, ClassID const & interfaceId, void ** out)
{
	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	*out = nullptr;
	if (outer != nullptr) {
		return static_cast<long>(0x80040110u); // CLASS_E_NOAGGREGATION
	}
	for (Registration const & entry : Registrations()) {
		if (Platform_SameId(entry.Id, classId)) {
			return entry.Creator(interfaceId, out);
		}
	}
	return static_cast<long>(0x80040154u); // REGDB_E_CLASSNOTREG
}

long Platform_OleRun(void * unknown)
{
	return unknown != nullptr ? 0 : static_cast<long>(0x80070057u); // S_OK / E_INVALIDARG
}

long Platform_OleLoadFromStream(IStream * stream, ClassID const & interfaceId, void ** out)
{
	if (stream == nullptr || out == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	*out = nullptr;
	unsigned char raw[16] = {};
	unsigned long got = 0;
	long result = stream->Read(raw, 16, &got);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	if (got != 16) {
		return static_cast<long>(0x8003001Eu); // STG_E_READFAULT
	}
	ClassID id;
	id.Data1 = static_cast<unsigned>(raw[0]) | static_cast<unsigned>(raw[1]) << 8 | static_cast<unsigned>(raw[2]) << 16
		| static_cast<unsigned>(raw[3]) << 24;
	id.Data2 = static_cast<unsigned short>(raw[4] | raw[5] << 8);
	id.Data3 = static_cast<unsigned short>(raw[6] | raw[7] << 8);
	std::memcpy(id.Data4, raw + 8, 8);
	result = Platform_CoCreateInstance(id, nullptr, 1, interfaceId, out);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	return static_cast<LocomotionClass *>(*out)->Load(stream);
}

long Platform_OleSaveToStream(LocomotionClass * object, IStream * stream)
{
	if (object == nullptr || stream == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	ClassID id{};
	long result = object->GetClassID(&id);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	unsigned char raw[16];
	raw[0] = static_cast<unsigned char>(id.Data1);
	raw[1] = static_cast<unsigned char>(id.Data1 >> 8);
	raw[2] = static_cast<unsigned char>(id.Data1 >> 16);
	raw[3] = static_cast<unsigned char>(id.Data1 >> 24);
	raw[4] = static_cast<unsigned char>(id.Data2);
	raw[5] = static_cast<unsigned char>(id.Data2 >> 8);
	raw[6] = static_cast<unsigned char>(id.Data3);
	raw[7] = static_cast<unsigned char>(id.Data3 >> 8);
	std::memcpy(raw + 8, id.Data4, 8);
	result = stream->Write(raw, 16, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	return object->Save(stream, 1);
}

namespace {

struct ActiveObject
{
	unsigned long Registration;
	void * Object;
};

std::vector<ActiveObject> & ActiveObjects()
{
	static std::vector<ActiveObject> list;
	return list;
}

unsigned long NextRegistration = 1;
void const * LastDisconnected = nullptr;
int OleInitializations = 0;

} // namespace

long Platform_RegisterActiveObject(void * object, ClassID const & /*classId*/, unsigned /*flags*/, unsigned long * registration)
{
	if (object == nullptr || registration == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	if (NextRegistration == 0xFFFFFFFFul) {
		NextRegistration = 1;
	}
	*registration = NextRegistration++;
	ActiveObjects().push_back(ActiveObject{*registration, object});
	return 0;
}

long Platform_RevokeActiveObject(unsigned long registration, void * /*reserved*/)
{
	auto & list = ActiveObjects();
	for (auto it = list.begin(); it != list.end(); ++it) {
		if (it->Registration == registration) {
			list.erase(it);
			return 0;
		}
	}
	return static_cast<long>(0x80070057u); // E_INVALIDARG
}

bool Platform_IsActiveObjectRegistered(unsigned long registration)
{
	for (ActiveObject const & entry : ActiveObjects()) {
		if (entry.Registration == registration) {
			return true;
		}
	}
	return false;
}

long Platform_CoDisconnectObject(void * object, unsigned long /*reserved*/)
{
	if (object == nullptr) {
		return static_cast<long>(0x80070057u); // E_INVALIDARG
	}
	LastDisconnected = object;
	return 0;
}

void const * Platform_LastDisconnectedObject()
{
	return LastDisconnected;
}

long Platform_OleInitialize(void * /*reserved*/)
{
	return OleInitializations++ == 0 ? 0 : 1; // S_OK / S_FALSE
}

void Platform_OleUninitialize()
{
	if (OleInitializations > 0) {
		--OleInitializations;
	}
}

int Platform_OleInitializeCount()
{
	return OleInitializations;
}

std::vector<Platform_PostedMessage> & Platform_PostedMessages()
{
	static std::vector<Platform_PostedMessage> queue;
	return queue;
}

int Platform_PostMessage(void * window, unsigned message, unsigned long wParam, long lParam)
{
	Platform_PostedMessages().push_back(Platform_PostedMessage{window, message, wParam, lParam});
	return 1;
}

void Platform_PostQuitMessage(int code)
{
	Platform_PostedMessages().push_back(
		Platform_PostedMessage{nullptr, 0x12u, static_cast<unsigned long>(static_cast<unsigned>(code)), 0}); // WM_QUIT
}

namespace {
void * LastMinimized = nullptr;
} // namespace

int Platform_CloseWindow(void * window)
{
	if (window == nullptr) {
		return 0;
	}
	LastMinimized = window;
	return 1;
}

void const * Platform_LastMinimizedWindow()
{
	return LastMinimized;
}
