#include "PV.h"

void PV::append(const Move& m)
{
	storage.push_back(storage.back());
	//Prepend the move to actual storage. For example:
	//before: 0 1 2, prepending -1
	//after push: 0 1 2 2
	//move 0 and 1 to 1 index further
	for (int i = storage.size() - 2; i >= 1; --i) storage[i] = storage[i - 1];
	storage[0] = m;
}

void PV::prepend(const Move& m)
{
	storage.push_back(m); //our PV is built from deepest nodes to shallowest, thus, prepending is much more common than appending, so it's stored backwards
}

PV_Array PV::getMoves() const
{
	//reverse order to not confuse consumers. Storage order is hidden from the users
	PV_Array ret;
	for (int j = storage.size() - 1; j >= 0; --j) ret.push_back(storage[j]);
	return ret;
}
