#pragma once
#include <cstdint>
#include <bit>

class BitRange
{
	uint64_t mask;

public:
	explicit BitRange(uint64_t mask) : mask(mask) {}

	class Iterator
	{
		uint64_t mask;

	public:
		explicit Iterator(uint64_t mask) : mask(mask) {}

		uint64_t operator*() const
		{
			return std::countr_zero(mask);
		}

		Iterator& operator++()
		{
			mask &= mask - 1;
			return *this;
		}

		bool operator!=(const Iterator& other) const
		{
			return mask != other.mask;
		}
	};

	Iterator begin() const { return Iterator(mask); }
	Iterator end() const { return Iterator(0); }
};