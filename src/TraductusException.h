#include <stdexcept>
#include <source_location>
class TraductusException : std::exception
{
public:
	TraductusException(std::string s, std::source_location = std::source_location::current());
	std::string asString() const;
private:
	std::string desc;
};