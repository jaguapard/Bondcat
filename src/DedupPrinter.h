#pragma once
#include <unordered_set>
#include <string>

class DedupPrinter
{
public:
	static void print(const std::string& s);
	static void clear();
private:
	static inline std::unordered_set<std::string> seenLines;
};