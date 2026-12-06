#include "DedupPrinter.h"
#include <iostream>

void DedupPrinter::print(const std::string& s)
{
	//split the text by '\n' and test/record each line
	if (s.empty()) return;
	size_t prev_pos = 0, pos;

	auto fn = [&]() {
		std::string sub = s.substr(prev_pos, pos - prev_pos);
		if (!seenLines.contains(sub))
		{
			seenLines.insert(sub);
			std::cout << sub << "\n";
			//if (s.length() > pos && s[pos] == '\n') std::cout << "\n";
		}
		prev_pos = pos + 1;
	};
	while ((pos = s.find('\n', prev_pos)) != s.npos)
	{
		fn();
	}
	if (prev_pos < s.length())
	{
		pos = s.length();
		fn();
	}
}

void DedupPrinter::clear()
{
	seenLines.clear();
}
