#include "platform/window.h"

namespace Platform {

void * (*SharedSectionMapper)(std::intptr_t handle) = nullptr;

void * Map_Shared_Section(std::intptr_t handle)
{
	return SharedSectionMapper != nullptr ? SharedSectionMapper(handle) : nullptr;
}

} // namespace Platform
