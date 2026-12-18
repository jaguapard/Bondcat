#pragma once
#include <array>

//Static size array, subscribtable by IndexType that is convertible to size_t
//Size of the array (N) is either equal to IndexType::COUNT or overridden manually by the user
template<typename ValueType, typename IndexType, size_t N = IndexType::COUNT>
class EnumArray
{
private:
	std::array<ValueType, N> arr;
public:
	ValueType& operator[](IndexType i) { return arr[static_cast<size_t>(i)]; };
	const ValueType& operator[](IndexType i) const { return arr[static_cast<size_t>(i)]; };
};