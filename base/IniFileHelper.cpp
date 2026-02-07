#include "IniFileHelper.h"

#include <fstream>
#include <vector>

std::string IniFileHelper::readValue(const std::string& iniPath, const std::string& section, const std::string& key)
{
	std::ifstream in(iniPath);
	if (!in.is_open()) return {};

	const std::string sectionTitle = "[" + section + "]";
	const std::string keyPrefix = key + "=";

	std::string line;
	bool inSection = false;
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();

		if (!line.empty() && line.front() == '[') {
			inSection = (line == sectionTitle);
			continue;
		}
		if (inSection && line.rfind(keyPrefix, 0) == 0) {
			return line.substr(keyPrefix.size());
		}
	}
	return {};
}

bool IniFileHelper::writeValue(const std::string& iniPath, const std::string& section, const std::string& key, const std::string& value)
{
	if (value.empty()) return false;

	std::ifstream in(iniPath);
	std::vector<std::string> lines;
	if (in.is_open()) {
		std::string line;
		while (std::getline(in, line)) {
			if (!line.empty() && line.back() == '\r') line.pop_back();
			lines.push_back(line);
		}
	}

	const std::string sectionTitle = "[" + section + "]";
	const std::string keyPrefix = key + "=";
	const std::string keyValue = keyPrefix + value;

	int sectionStart = -1;
	int sectionEnd = static_cast<int>(lines.size());
	for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
		if (lines[i] == sectionTitle) {
			sectionStart = i;
			for (int j = i + 1; j < static_cast<int>(lines.size()); ++j) {
				if (!lines[j].empty() && lines[j][0] == '[') {
					sectionEnd = j;
					break;
				}
			}
			break;
		}
	}

	if (sectionStart < 0) {
		if (!lines.empty() && !lines.back().empty()) lines.push_back("");
		lines.push_back(sectionTitle);
		lines.push_back(keyValue);
	}
	else {
		bool replaced = false;
		for (int i = sectionStart + 1; i < sectionEnd; ++i) {
			if (lines[i].rfind(keyPrefix, 0) == 0) {
				lines[i] = keyValue;
				replaced = true;
				break;
			}
		}
		if (!replaced) lines.insert(lines.begin() + sectionEnd, keyValue);
	}

	std::ofstream out(iniPath, std::ios::trunc);
	if (!out.is_open()) return false;
	for (size_t i = 0; i < lines.size(); ++i) {
		out << lines[i];
		if (i + 1 < lines.size()) out << "\n";
	}
	return true;
}

