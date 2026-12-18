#pragma once
#include <unordered_map>
#include <string>
#include "UCI_Codec.h"
class UCI_Printer
{
public:
	static std::string serializeWithLineDedup(UCI_Codec u);
	static void clear();
private:
	static inline std::unordered_map<uint64_t, std::string> seenLineTokensAndContents;
};