#include "StringHelper.h"
#include <cstdio>
#include <vector>

namespace vks
{
std::string StringHelper::strFormat(const char* format, ...)
{
	if (!format) return std::string();

	va_list args;
	va_start(args, format);
	std::string result = vstrFormat(format, args);
	va_end(args);
	return result;
}

std::string StringHelper::vstrFormat(const char* format, va_list args)
{
	if (!format) return std::string();

	va_list countArgs;
	va_copy(countArgs, args);
	const int length = std::vsnprintf(nullptr, 0, format, countArgs);
	va_end(countArgs);
	if (length <= 0) return std::string();

	std::vector<char> buffer(static_cast<size_t>(length) + 1u, '\0');
	va_list writeArgs;
	va_copy(writeArgs, args);
	std::vsnprintf(buffer.data(), buffer.size(), format, writeArgs);
	va_end(writeArgs);
	return std::string(buffer.data(), static_cast<size_t>(length));
}

void StringHelper::print(const std::string& text, bool withNewLine)
{
	std::fputs(text.c_str(), stdout);
	if (withNewLine) std::fputc('\n', stdout);
	std::fflush(stdout);
}

void StringHelper::printFormat(const char* format, ...)
{
	if (!format) return;

	va_list args;
	va_start(args, format);
	std::string text = vstrFormat(format, args);
	va_end(args);
	print(text, true);
}
}
