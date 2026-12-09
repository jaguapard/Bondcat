#include "PV.h"

/*
void PV::append(const Move& m)
{
	
}

void PV::append(const PV& what)
{
	assert(what.storage.size() + storage.size() <= MAX_PV_LENGTH);
	for (const auto& it : what.getMoves()) append(it);
}

void PV::prepend(const PV& what)
{
	assert(what.storage.size() + storage.size() <= MAX_PV_LENGTH);
	for (const auto& it : what.getMoves()) append(it);
}
*/

PV_Array PV::getMoves() const
{
	//reverse order to not confuse consumers. Storage order is hidden from the users
	PV_Array ret;
	for (int j = storage.size() - 1; j >= 0; --j) ret.push_back(storage[j]);
	return ret;
}

PV PV::concat(const PV& lhs, const Move& rhs)
{
	assert(lhs.storage.size() < MAX_PV_LENGTH);
	PV ret = lhs;
	if (ret.storage.size() == 0) ret.storage.push_back(rhs);
	else
	{
		ret.storage.push_back(ret.storage.back());
		//Prepend the move to actual storage. For example:
		//before: 0 1 2, prepending -1
		//after push: 0 1 2 2
		//move 0 and 1 to 1 index further
		for (int i = ret.storage.size() - 2; i >= 1; --i) ret.storage[i] = ret.storage[i - 1];
		ret.storage[0] = rhs;
	}
	return ret;
}

PV PV::concat(const Move& lhs, const PV& rhs)
{
	assert(rhs.storage.size() < MAX_PV_LENGTH);
	PV ret = rhs;
	ret.storage.push_back(lhs); //our PV is built from deepest nodes to shallowest, thus, prepending is much more common than appending, so it's stored backwards
	return ret;
}

PV PV::concat(const PV& lhs, const PV& rhs)
{
	assert(lhs.storage.size() + rhs.storage.size() <= MAX_PV_LENGTH);
	PV ret;
	for (const auto& it : lhs.getMoves()) ret = PV::concat(ret, it);
	for (const auto& it : rhs.getMoves()) ret = PV::concat(ret, it);
	return ret;
}
