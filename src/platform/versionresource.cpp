#include "platform/versionresource.h"

namespace Platform {

void (*GetVersionResourceHandler)(VersionResource * resource) = nullptr;

void Get_Version_Resource(VersionResource * resource)
{
	if (GetVersionResourceHandler != nullptr) {
		GetVersionResourceHandler(resource);
		return;
	}
	*resource = VersionResource();
}

char const * VersionResource::Find(char const * subBlock) const
{
	for (auto const & entry : Strings) {
		if (entry.first == subBlock) {
			return entry.second.empty() ? nullptr : entry.second.c_str();
		}
	}
	return nullptr;
}

} // namespace Platform
