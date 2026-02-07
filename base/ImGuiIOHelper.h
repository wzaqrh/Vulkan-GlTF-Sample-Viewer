#pragma once

#include <string>

class ImGuiIOHelper
{
public:
	static std::string getIniPath();
	static std::string getAppIniPath();
	static bool readValue(const std::string& section, const std::string& key, std::string& outValue);
	static bool writeValue(const std::string& section, const std::string& key, const std::string& value);
	static bool readValueApp(const std::string& section, const std::string& key, std::string& outValue);
	static bool writeValueApp(const std::string& section, const std::string& key, const std::string& value);

	static bool readBool(const std::string& section, const std::string& key, bool& outValue);
	static bool writeBool(const std::string& section, const std::string& key, bool value);
	static bool readBoolApp(const std::string& section, const std::string& key, bool& outValue);
	static bool writeBoolApp(const std::string& section, const std::string& key, bool value);

	static bool readInt(const std::string& section, const std::string& key, int& outValue);
	static bool writeInt(const std::string& section, const std::string& key, int value);
	static bool readIntApp(const std::string& section, const std::string& key, int& outValue);
	static bool writeIntApp(const std::string& section, const std::string& key, int value);
};
