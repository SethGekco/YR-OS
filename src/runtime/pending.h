#pragma once

// Not a game function: the seam device for call cycles (AGENTS.md).
//
// A function that converted code must call before it can be converted
// itself is declared with the signature read from its pseudocode, and its
// definition is the single call
//
//     (marker line: "pending 0xADDRESS Class::Method(params)" after "//")
//     return Pending::Call<R>(0xADDRESS, this, &coords, damage, ...);
//
// Call looks up the handler a test installed for the address and calls it.
// With no handler, or one of another signature, it prints a message naming
// the address to stderr and aborts: nothing is invented. Converting the
// function replaces the marker with `// gamemd` and the call with the body.
//
// Arguments are taken by value as the call spells them, so pointers and
// references travel as pointers: a handler for a member function taking
// (CoordStruct const &, int) has the signature
// R(Class *, CoordStruct const *, int). The signature must match exactly
// (no conversions); a handler written with other parameter types is the
// "other signature" abort.
//
// For tests:
//     Pending::Install(0x489280, [](MapClass *, CoordStruct const *, ...) { ... });
//     Pending::Installed(0x489280)
//     Pending::Remove(0x489280);
//     Pending::Handler h(0x489280, callable);   // removed at scope end

#include <functional>
#include <memory>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace Pending {

namespace Detail {

// One address per signature: the identity of R(A...).
template<typename Signature>
struct Tag
{
	static inline char Id = 0;
};

// The signature of a callable: a function, a function pointer, a
// std::function or an object with one operator() (a lambda).
template<typename F>
struct SignatureOf;
template<typename R, typename... A>
struct SignatureOf<R (*)(A...)> { using Type = R(A...); };
template<typename R, typename... A>
struct SignatureOf<R (*)(A...) noexcept> { using Type = R(A...); };
template<typename R, typename... A>
struct SignatureOf<R(A...)> { using Type = R(A...); };
template<typename R, typename... A>
struct SignatureOf<std::function<R(A...)>> { using Type = R(A...); };
template<typename C, typename R, typename... A>
struct SignatureOf<R (C::*)(A...)> { using Type = R(A...); };
template<typename C, typename R, typename... A>
struct SignatureOf<R (C::*)(A...) const> { using Type = R(A...); };
template<typename C, typename R, typename... A>
struct SignatureOf<R (C::*)(A...) noexcept> { using Type = R(A...); };
template<typename C, typename R, typename... A>
struct SignatureOf<R (C::*)(A...) const noexcept> { using Type = R(A...); };
template<typename F>
	requires requires { &F::operator(); }
struct SignatureOf<F> : SignatureOf<decltype(&F::operator())> {};

// What the registry keeps for an address: the signature's identity and
// name, and the std::function<Signature> behind a typeless pointer.
struct Entry
{
	char const * Tag = nullptr;
	char const * SignatureName = "";
	std::shared_ptr<void> Function;
};

void Store(unsigned address, Entry entry);
// The entry for `address`; null without one.
Entry const * Find(unsigned address);
// Print "unconverted function 0x%06X called" and abort.
[[noreturn]] void Fail_Unhandled(unsigned address);
// Print the two signatures and abort.
[[noreturn]] void Fail_Mismatch(unsigned address, char const * installed, char const * called);

} // namespace Detail

// Install `handler` for `address`, replacing an earlier one.
template<typename F>
void Install(unsigned address, F handler)
{
	using Signature = typename Detail::SignatureOf<std::decay_t<F>>::Type;
	Detail::Entry entry;
	entry.Tag = &Detail::Tag<Signature>::Id;
	entry.SignatureName = typeid(Signature).name();
	entry.Function = std::make_shared<std::function<Signature>>(std::move(handler));
	Detail::Store(address, std::move(entry));
}

// Forget the handler for `address` (nothing happens without one).
void Remove(unsigned address);

// Whether a handler is installed for `address`.
bool Installed(unsigned address);

// The seam itself: call the handler for `address` with `args`.
template<typename R, typename... A>
R Call(unsigned address, A... args)
{
	using Signature = R(A...);
	Detail::Entry const * entry = Detail::Find(address);
	if (entry == nullptr) {
		Detail::Fail_Unhandled(address);
	}
	if (entry->Tag != &Detail::Tag<Signature>::Id) {
		Detail::Fail_Mismatch(address, entry->SignatureName, typeid(Signature).name());
	}
	// A copy keeps the callable alive when the handler removes itself.
	std::shared_ptr<void> keep = entry->Function;
	auto const & function = *static_cast<std::function<Signature> const *>(keep.get());
	return function(args...);
}

// A handler for the length of a scope.
class Handler
{
public:
	template<typename F>
	Handler(unsigned address, F handler) : Address(address)
	{
		Install(address, std::move(handler));
	}
	~Handler() { Remove(Address); }
	Handler(Handler const &) = delete;
	Handler & operator=(Handler const &) = delete;

private:
	unsigned Address;
};

} // namespace Pending
