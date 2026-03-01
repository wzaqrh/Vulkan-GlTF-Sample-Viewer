#include "ModelLoadProgress.h"

#if defined(_WIN32)

#include <CommCtrl.h>
#include <algorithm>
#include <filesystem>

#pragma comment(lib, "Comctl32.lib")

namespace
{
	const wchar_t* kWindowClassName = L"GLTFSampleViewer.ModelLoadProgress";
}

ModelLoadProgress::~ModelLoadProgress()
{
	end();
}

void ModelLoadProgress::ensureWindowClass()
{
	static bool created = false;
	if (created) return;

	WNDCLASSW wc{};
	wc.lpfnWndProc = &ModelLoadProgress::windowProc;
	wc.hInstance = GetModuleHandleW(nullptr);
	wc.lpszClassName = kWindowClassName;
	wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
	RegisterClassW(&wc);

	INITCOMMONCONTROLSEX cex{};
	cex.dwSize = sizeof(cex);
	cex.dwICC = ICC_PROGRESS_CLASS;
	InitCommonControlsEx(&cex);

	created = true;
}

std::wstring ModelLoadProgress::utf8ToWide(const std::string& value)
{
	if (value.empty()) return {};
	const int length = MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
	if (length <= 1) return {};
	std::wstring out(static_cast<size_t>(length - 1), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, out.data(), length);
	return out;
}

LRESULT CALLBACK ModelLoadProgress::windowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	switch (msg) {
	case WM_CLOSE:
		return 0;
	default:
		return DefWindowProcW(hwnd, msg, wParam, lParam);
	}
}

bool ModelLoadProgress::begin(const std::string& title, const std::string& filePath)
{
	end();
	ensureWindowClass();

	std::filesystem::path p(filePath);
	const std::string labelText = "Loading: " + p.filename().string();
	const std::wstring wideTitle = utf8ToWide(title.empty() ? std::string("Loading glTF") : title);
	const std::wstring wideText = utf8ToWide(labelText);

	const int windowWidth = 420;
	const int windowHeight = 140;
	window_ = CreateWindowExW(
		WS_EX_TOOLWINDOW,
		kWindowClassName,
		wideTitle.empty() ? L"Loading glTF" : wideTitle.c_str(),
		WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
		CW_USEDEFAULT, CW_USEDEFAULT, windowWidth, windowHeight,
		nullptr,
		nullptr,
		GetModuleHandleW(nullptr),
		nullptr);
	if (!window_) return false;

	RECT clientRect{};
	GetClientRect(window_, &clientRect);
	const int margin = 16;
	const int clientWidth = static_cast<int>(clientRect.right - clientRect.left);
	const int contentWidth = std::max(120, clientWidth - margin * 2);

	text_ = CreateWindowExW(
		0,
		L"STATIC",
		wideText.c_str(),
		WS_CHILD | WS_VISIBLE,
		margin, 16, contentWidth, 20,
		window_,
		nullptr,
		GetModuleHandleW(nullptr),
		nullptr);

	progress_ = CreateWindowExW(
		0,
		PROGRESS_CLASSW,
		L"",
		WS_CHILD | WS_VISIBLE,
		margin, 48, contentWidth, 24,
		window_,
		nullptr,
		GetModuleHandleW(nullptr),
		nullptr);
	if (!progress_) {
		end();
		return false;
	}

	SendMessageW(progress_, PBM_SETRANGE32, 0, 1000);
	SendMessageW(progress_, PBM_SETPOS, 0, 0);
	ShowWindow(window_, SW_SHOW);
	UpdateWindow(window_);
	pumpMessages();
	return true;
}

void ModelLoadProgress::setProgress(float value)
{
	if (!progress_) return;
	const float clamped = std::clamp(value, 0.0f, 1.0f);
	const int pos = static_cast<int>(clamped * 1000.0f);
	SendMessageW(progress_, PBM_SETPOS, pos, 0);
	pumpMessages();
}

void ModelLoadProgress::pumpMessages()
{
	MSG msg{};
	while (PeekMessageW(&msg, window_, 0, 0, PM_REMOVE)) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
}

void ModelLoadProgress::end()
{
	if (!window_) return;
	DestroyWindow(window_);
	window_ = nullptr;
	text_ = nullptr;
	progress_ = nullptr;
}

#else

ModelLoadProgress::~ModelLoadProgress() = default;
bool ModelLoadProgress::begin(const std::string&, const std::string&) { return false; }
void ModelLoadProgress::setProgress(float) {}
void ModelLoadProgress::end() {}

#endif
