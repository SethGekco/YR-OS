#pragma once

#include <new>
#include <type_traits>
#include <utility>

// Not a game function. The executable makes a game object with
// `operator new(size)` followed by the constructor, and every such place
// handles a null block ("out of memory") by making nothing. A class whose
// vtable still has slots without a converted body is abstract here (the
// slot rule: `= 0` with a fake in tests/fakes.h), so `new T(...)` cannot be
// compiled for it. GameNew stands in for that pair: for a concrete T it is
// `new (std::nothrow) T(args...)`; for a T that is still abstract it
// answers null, the out-of-memory answer, without evaluating anything
// else. MERGE: it becomes the plain allocation by itself as soon as the
// class's last pure slot is converted.
template<class T, class... Args>
T * GameNew(Args &&... args)
{
	if constexpr (std::is_abstract_v<T>) {
		((void)args, ...);
		return nullptr;
	} else {
		return new (std::nothrow) T(std::forward<Args>(args)...);
	}
}

// Whether GameNew<T> makes objects yet (for tests that pin the callers).
template<class T>
inline constexpr bool GameNewWorks = !std::is_abstract_v<T>;
