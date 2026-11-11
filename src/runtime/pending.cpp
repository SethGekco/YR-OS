#include "runtime/pending.h"

#include <cstdio>
#include <cstdlib>
#include <map>

// Not game functions: the registry behind the pending seams (pending.h).

namespace Pending {

namespace {

// Built on first use, so a seam called during static initialization finds
// it.
std::map<unsigned, Detail::Entry> & Registry()
{
	static std::map<unsigned, Detail::Entry> registry;
	return registry;
}

} // namespace

namespace Detail {

void Store(unsigned address, Entry entry)
{
	Registry()[address] = std::move(entry);
}

Entry const * Find(unsigned address)
{
	auto const found = Registry().find(address);
	return found != Registry().end() ? &found->second : nullptr;
}

void Fail_Unhandled(unsigned address)
{
	std::fprintf(stderr, "unconverted function 0x%06X called\n", address);
	std::fflush(stderr);
	std::abort();
}

void Fail_Mismatch(unsigned address, char const * installed, char const * called)
{
	std::fprintf(stderr, "unconverted function 0x%06X called with signature %s, its handler has %s\n",
		address, called, installed);
	std::fflush(stderr);
	std::abort();
}

} // namespace Detail

void Remove(unsigned address)
{
	Registry().erase(address);
}

bool Installed(unsigned address)
{
	return Registry().find(address) != Registry().end();
}

} // namespace Pending
