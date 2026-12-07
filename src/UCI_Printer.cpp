#include "UCI_Printer.h"

std::string UCI_Printer::serializeWithLineDedup(UCI_Codec u)
{
	for (size_t i = 0; i < u.infoLines.size(); ++i)
	{
		//if haven't seen this line's token yet or it's contents changed, pass and add to the seen list, else remove
		uint64_t token = u.infoLines[i].token;
		std::string s = u.infoLines[i].toString();

		if (seenLineTokensAndContents.contains(token) && seenLineTokensAndContents[token] == s) u.infoLines.erase(u.infoLines.begin() + i--);
		else seenLineTokensAndContents[token] = s;
	}
	return u.toString();
}

void UCI_Printer::clear()
{
	seenLineTokensAndContents.clear();
}
