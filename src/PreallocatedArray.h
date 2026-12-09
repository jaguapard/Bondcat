#pragma once
#include <array>
#include <assert.h>
#include <optional>

//Stack-located pre-allocated array with fixed max size. Starts out empty
template <typename T, size_t N>
class PreallocatedArray
{
private:
	size_t count = 0;
	std::array<T, N> arr;
public:
	PreallocatedArray() {};
	PreallocatedArray(const PreallocatedArray<T, N>& other)
	{
		count = other.count;
		for (size_t i = 0; i < count; ++i) arr[i] = other[i];
	}
	bool isEmpty() const
	{
		return size() == 0;
	}
	void push_back(const T& value)
	{
		assert(count < N);
		//if (count >= N) throw std::out_of_range("PreallocatedArray overflow");
		arr[count++] = value;
	}

	T& operator[](size_t i) { return arr[i]; }
	const T& operator[](size_t i) const { return arr[i]; }

	void pop_back()
	{
		assert(count > 0);
		--count;
	}

	//Returns an index of first entrance of value in the array or nullopt if the value is not in the array
	std::optional<uint32_t> find(const T& value) const
	{
		for (size_t i = 0; i < count; ++i)
		{
			if (arr[i] == value) return i;
		}
		return std::nullopt;
	}

	T& back() { return arr[count - 1]; }
	const T& back() const { return arr[count - 1]; }

	void resize(size_t s)
	{
		count = s;
	}

	auto begin() { return arr.begin(); }
	const auto begin() const { return arr.begin(); }
	auto end() { return arr.begin() + count; }
	const auto end() const { return arr.begin() + count; }

	size_t size() const { return count; }
	size_t capacity() const { return N; }
};