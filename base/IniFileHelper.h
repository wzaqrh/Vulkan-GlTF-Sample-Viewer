#pragma once

#include <string>

class IniFileHelper
{
public:
	static std::string readValue(const std::string& iniPath, const std::string& section, const std::string& key);
	static void writeValue(const std::string& iniPath, const std::string& section, const std::string& key, const std::string& value);
};

