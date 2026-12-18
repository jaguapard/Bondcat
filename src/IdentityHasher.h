#pragma once
#include <stdint.h>
//std::unordered_* collection compatible struct that returns it's input as hash
//Useful if you want only to store hashes of the keys instead of keys themselves or avoid hash recalculation in collection
struct IdentityHasher
{
	size_t operator()(uint64_t v) const noexcept
	{
		return v;
	}
};