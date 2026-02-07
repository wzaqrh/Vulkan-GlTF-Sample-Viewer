#include "ImGuiIOHelper.h"

#include "IniFileHelper.h"
#include <imgui.h>
#include <cstdlib>

std::string ImGuiIOHelper::getIniPath()
{
	ImGuiIO& io = ImGui::GetIO();
	if (io.IniFilename && io.IniFilename[0]) return io.IniFilename;
	return "imgui.ini";
}

std::string ImGuiIOHelper::getAppIniPath()
{
	return "gltfsampleviewer.ini";
}

bool ImGuiIOHelper::readValue(const std::string& section, const std::string& key, std::string& outValue)
{
	const std::string iniPath = getIniPath();
	outValue = IniFileHelper::readValue(iniPath, section, key);
	return !outValue.empty();
}

bool ImGuiIOHelper::writeValue(const std::string& section, const std::string& key, const std::string& value)
{
	const std::string iniPath = getIniPath();
	return IniFileHelper::writeValue(iniPath, section, key, value);
}

bool ImGuiIOHelper::readValueApp(const std::string& section, const std::string& key, std::string& outValue)
{
	const std::string iniPath = getAppIniPath();
	outValue = IniFileHelper::readValue(iniPath, section, key);
	return !outValue.empty();
}

bool ImGuiIOHelper::writeValueApp(const std::string& section, const std::string& key, const std::string& value)
{
	const std::string iniPath = getAppIniPath();
	return IniFileHelper::writeValue(iniPath, section, key, value);
}

bool ImGuiIOHelper::readBool(const std::string& section, const std::string& key, bool& outValue)
{
	std::string value;
	if (!readValue(section, key, value)) return false;
	outValue = (value == "1" || value == "true" || value == "True");
	return true;
}

bool ImGuiIOHelper::writeBool(const std::string& section, const std::string& key, bool value)
{
	return writeValue(section, key, value ? "1" : "0");
}

bool ImGuiIOHelper::readBoolApp(const std::string& section, const std::string& key, bool& outValue)
{
	std::string value;
	if (!readValueApp(section, key, value)) return false;
	outValue = (value == "1" || value == "true" || value == "True");
	return true;
}

bool ImGuiIOHelper::writeBoolApp(const std::string& section, const std::string& key, bool value)
{
	return writeValueApp(section, key, value ? "1" : "0");
}

bool ImGuiIOHelper::readInt(const std::string& section, const std::string& key, int& outValue)
{
	std::string value;
	if (!readValue(section, key, value)) return false;
	outValue = std::atoi(value.c_str());
	return true;
}

bool ImGuiIOHelper::writeInt(const std::string& section, const std::string& key, int value)
{
	return writeValue(section, key, std::to_string(value));
}

bool ImGuiIOHelper::readIntApp(const std::string& section, const std::string& key, int& outValue)
{
	std::string value;
	if (!readValueApp(section, key, value)) return false;
	outValue = std::atoi(value.c_str());
	return true;
}

bool ImGuiIOHelper::writeIntApp(const std::string& section, const std::string& key, int value)
{
	return writeValueApp(section, key, std::to_string(value));
}
