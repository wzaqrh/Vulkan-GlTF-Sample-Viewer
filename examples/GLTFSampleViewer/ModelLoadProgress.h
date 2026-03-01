#pragma once

#include <string>

#if defined(_WIN32)
#include <windows.h>
#endif

class ModelLoadProgress
{
public:
	ModelLoadProgress() = default;
	~ModelLoadProgress();

	bool begin(const std::string& title, const std::string& filePath);
	void setProgress(float value);
	void end();

private:
#if defined(_WIN32)
	void pumpMessages();
	static void ensureWindowClass();
	static std::wstring utf8ToWide(const std::string& value);
	static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

	HWND window_ = nullptr;
	HWND text_ = nullptr;
	HWND progress_ = nullptr;
#endif
};
