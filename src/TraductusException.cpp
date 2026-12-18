#include "TraductusException.h"
#include <sstream>

TraductusException::TraductusException(std::string s, std::source_location loc)
{
	std::stringstream ss(s);
	ss << "Uncaught exception at " << loc.file_name() << ", line " << loc.line() << ", col " << loc.column() << ": " << s;
	this->desc = ss.str();
}

std::string TraductusException::asString() const
{
	return desc;
}
