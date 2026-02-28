#pragma once

#include <cstdarg>
#include <string>

namespace vks
{
class StringHelper
{
public:
	static std::string strFormat(const char* format, ...);
	static std::string vstrFormat(const char* format, va_list args);

	static void print(const std::string& text, bool withNewLine = true);
	static void printFormat(const char* format, ...);
};
}
