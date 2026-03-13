#include "VulkanGLTFSampleViewer.h"
#include "ImGuiIOHelper.h"
#include "IniFileHelper.h"
#include "ResourceUuid.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <sstream>
#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#endif

#ifdef _WIN32
static std::string WideToUtf8(const std::wstring& wide)
{
	if (wide.empty()) return {};
	int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), nullptr, 0, nullptr, nullptr);
	if (len <= 0) return {};
	std::string out(len, '\0');
	WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), (int)wide.size(), out.data(), len, nullptr, nullptr);
	return out;
}

static std::string OpenModelFileDialog(const std::string& initialPathOrDir)
{
	wchar_t fileBuffer[MAX_PATH] = { 0 };
	wchar_t dirBuffer[MAX_PATH] = { 0 };

	if (!initialPathOrDir.empty()) {
		const bool hasExt = std::filesystem::path(initialPathOrDir).has_extension();
		const std::string initialDir = hasExt ? std::filesystem::path(initialPathOrDir).parent_path().string() : initialPathOrDir;

		if (hasExt) {
			std::wstring wfile;
			int len = MultiByteToWideChar(CP_UTF8, 0, initialPathOrDir.c_str(), -1, nullptr, 0);
			if (len > 0 && len <= MAX_PATH) {
				wfile.resize(len - 1);
				MultiByteToWideChar(CP_UTF8, 0, initialPathOrDir.c_str(), -1, wfile.data(), len);
				wcsncpy_s(fileBuffer, wfile.c_str(), _TRUNCATE);
			}
		}

		if (!initialDir.empty()) {
			std::wstring wdir;
			int len = MultiByteToWideChar(CP_UTF8, 0, initialDir.c_str(), -1, nullptr, 0);
			if (len > 0 && len <= MAX_PATH) {
				wdir.resize(len - 1);
				MultiByteToWideChar(CP_UTF8, 0, initialDir.c_str(), -1, wdir.data(), len);
				wcsncpy_s(dirBuffer, wdir.c_str(), _TRUNCATE);
			}
		}
	}

	OPENFILENAMEW ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetActiveWindow();
	ofn.lpstrFile = fileBuffer;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = L"glTF Files (*.gltf;*.glb)\0*.gltf;*.glb\0All Files (*.*)\0*.*\0";
	ofn.nFilterIndex = 1;
	ofn.lpstrInitialDir = dirBuffer[0] ? dirBuffer : nullptr;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

	if (!GetOpenFileNameW(&ofn)) return {};
	return WideToUtf8(fileBuffer);
}

static void SetupInitialPathBuffers(const std::string& initialPathOrDir, wchar_t fileBuffer[MAX_PATH], wchar_t dirBuffer[MAX_PATH])
{
	if (!initialPathOrDir.empty()) {
		const bool hasExt = std::filesystem::path(initialPathOrDir).has_extension();
		const std::string initialDir = hasExt ? std::filesystem::path(initialPathOrDir).parent_path().string() : initialPathOrDir;

		if (hasExt) {
			std::wstring wfile;
			int len = MultiByteToWideChar(CP_UTF8, 0, initialPathOrDir.c_str(), -1, nullptr, 0);
			if (len > 0 && len <= MAX_PATH) {
				wfile.resize(len - 1);
				MultiByteToWideChar(CP_UTF8, 0, initialPathOrDir.c_str(), -1, wfile.data(), len);
				wcsncpy_s(fileBuffer, MAX_PATH, wfile.c_str(), _TRUNCATE);
			}
		}

		if (!initialDir.empty()) {
			std::wstring wdir;
			int len = MultiByteToWideChar(CP_UTF8, 0, initialDir.c_str(), -1, nullptr, 0);
			if (len > 0 && len <= MAX_PATH) {
				wdir.resize(len - 1);
				MultiByteToWideChar(CP_UTF8, 0, initialDir.c_str(), -1, wdir.data(), len);
				wcsncpy_s(dirBuffer, MAX_PATH, wdir.c_str(), _TRUNCATE);
			}
		}
	}
}

static std::string OpenCameraIniFileDialog(const std::string& initialPathOrDir)
{
	wchar_t fileBuffer[MAX_PATH] = { 0 };
	wchar_t dirBuffer[MAX_PATH] = { 0 };
	SetupInitialPathBuffers(initialPathOrDir, fileBuffer, dirBuffer);

	OPENFILENAMEW ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetActiveWindow();
	ofn.lpstrFile = fileBuffer;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = L"INI Files (*.ini)\0*.ini\0All Files (*.*)\0*.*\0";
	ofn.nFilterIndex = 1;
	ofn.lpstrInitialDir = dirBuffer[0] ? dirBuffer : nullptr;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

	if (!GetOpenFileNameW(&ofn)) return {};
	return WideToUtf8(fileBuffer);
}

static std::string OpenTextureFileDialog(const std::string& initialPathOrDir)
{
	wchar_t fileBuffer[MAX_PATH] = { 0 };
	wchar_t dirBuffer[MAX_PATH] = { 0 };
	SetupInitialPathBuffers(initialPathOrDir, fileBuffer, dirBuffer);

	OPENFILENAMEW ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetActiveWindow();
	ofn.lpstrFile = fileBuffer;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = L"Texture Files (*.png;*.ktx;*.ktx2)\0*.png;*.ktx;*.ktx2\0All Files (*.*)\0*.*\0";
	ofn.nFilterIndex = 1;
	ofn.lpstrInitialDir = dirBuffer[0] ? dirBuffer : nullptr;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

	if (!GetOpenFileNameW(&ofn)) return {};
	return WideToUtf8(fileBuffer);
}

static std::string OpenPanoramaFileDialog(const std::string& initialPathOrDir)
{
	wchar_t fileBuffer[MAX_PATH] = { 0 };
	wchar_t dirBuffer[MAX_PATH] = { 0 };
	SetupInitialPathBuffers(initialPathOrDir, fileBuffer, dirBuffer);

	OPENFILENAMEW ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetActiveWindow();
	ofn.lpstrFile = fileBuffer;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = L"Panorama Files (*.hdr;*.png;*.jpg;*.jpeg)\0*.hdr;*.png;*.jpg;*.jpeg\0All Files (*.*)\0*.*\0";
	ofn.nFilterIndex = 1;
	ofn.lpstrInitialDir = dirBuffer[0] ? dirBuffer : nullptr;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

	if (!GetOpenFileNameW(&ofn)) return {};
	return WideToUtf8(fileBuffer);
}

static std::string SaveCameraIniFileDialog(const std::string& initialPathOrDir)
{
	wchar_t fileBuffer[MAX_PATH] = { 0 };
	wchar_t dirBuffer[MAX_PATH] = { 0 };
	SetupInitialPathBuffers(initialPathOrDir, fileBuffer, dirBuffer);

	OPENFILENAMEW ofn = {};
	ofn.lStructSize = sizeof(ofn);
	ofn.hwndOwner = GetActiveWindow();
	ofn.lpstrFile = fileBuffer;
	ofn.nMaxFile = MAX_PATH;
	ofn.lpstrFilter = L"INI Files (*.ini)\0*.ini\0All Files (*.*)\0*.*\0";
	ofn.nFilterIndex = 1;
	ofn.lpstrDefExt = L"ini";
	ofn.lpstrInitialDir = dirBuffer[0] ? dirBuffer : nullptr;
	ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

	if (!GetSaveFileNameW(&ofn)) return {};
	std::string outputPath = WideToUtf8(fileBuffer);
	if (!outputPath.empty() && !std::filesystem::path(outputPath).has_extension()) outputPath += ".ini";
	return outputPath;
}
#else
static std::string OpenCameraIniFileDialog(const std::string&)
{
	return {};
}

static std::string OpenTextureFileDialog(const std::string&)
{
	return {};
}

static std::string OpenPanoramaFileDialog(const std::string&)
{
	return {};
}

static std::string SaveCameraIniFileDialog(const std::string&)
{
	return {};
}
#endif

static void ImGui_Combo(std::string uiName, std::map<int, std::string> channelMap, int& channelIndex)
{
	if (ImGui::BeginCombo(uiName.c_str(), channelMap[channelIndex].c_str()))
	{
		for (const auto& pair : channelMap) {
			int id = pair.first;
			const char* label = pair.second.c_str();
			bool isSelected = (channelIndex == id);
			if (ImGui::Selectable(label, isSelected)) {
				channelIndex = id;
			}
			if (isSelected) {
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}
}
static void ImGui_ScrollView(std::string uiName, ImVec2 scrollViewSize, std::map<int, std::string> channelMap, int& channelIndex)
{
	ImGui::BeginChild(uiName.c_str(), scrollViewSize, true, ImGuiWindowFlags_None);
	for (const auto& pair : channelMap) {
		int id = pair.first;
		const char* label = pair.second.c_str();
		bool isSelected = (channelIndex == id);
		if (ImGui::Selectable(label, isSelected)) {
			channelIndex = id;
		}
	}
	ImGui::EndChild();
}

static int getIndex(std::vector<std::string> strlist, std::string str)
{
	for (int i = 0; i < strlist.size(); ++i) {
		if (strlist[i] == str)
			return i;
	}
	return 0;
}
static std::map<int, std::string> vector2map(std::vector<std::string> strlist) {
	std::map<int, std::string> mapping;
	int index = 0;
	for (std::string name : strlist) {
		mapping[index++] = name;
	}
	return mapping;
}

static bool ParseShaderMacros(const char* text, ShaderMacros& outMacros, std::string& outError)
{
	outMacros.clear();
	outError.clear();
	if (!text) return true;

	std::istringstream iss(text);
	std::string token;
	while (iss >> token) {
		const size_t eq = token.find('=');
		if (eq == std::string::npos || eq != token.rfind('=')) {
			outError = "Invalid token (expect NAME=VALUE): " + token;
			return false;
		}
		const std::string name = token.substr(0, eq);
		const std::string valueStr = token.substr(eq + 1);
		if (name.empty()) {
			outError = "Macro name is empty";
			return false;
		}
		for (size_t i = 0; i < name.size(); ++i) {
			const unsigned char c = static_cast<unsigned char>(name[i]);
			if (i == 0) {
				if (!(std::isalpha(c) || c == '_')) {
					outError = "Macro name must start with a letter or underscore: " + name;
					return false;
				}
			} else {
				if (!(std::isalnum(c) || c == '_')) {
					outError = "Macro name has invalid character: " + name;
					return false;
				}
			}
		}
		if (valueStr.empty()) {
			outError = "Macro value is empty: " + name;
			return false;
		}
		size_t pos = 0;
		if (valueStr[0] == '+' || valueStr[0] == '-') pos = 1;
		if (pos >= valueStr.size()) {
			outError = "Macro value is not a number: " + valueStr;
			return false;
		}
		for (; pos < valueStr.size(); ++pos) {
			const unsigned char c = static_cast<unsigned char>(valueStr[pos]);
			if (!std::isdigit(c)) {
				outError = "Macro value is not a number: " + valueStr;
				return false;
			}
		}
		const int value = std::atoi(valueStr.c_str());
		outMacros.set(name, value);
	}
	return true;
}

static bool writeIniFloat(const std::string& iniPath, const std::string& section, const std::string& key, float value)
{
	return IniFileHelper::writeValue(iniPath, section, key, std::to_string(value));
}

static bool readIniFloat(const std::string& iniPath, const std::string& section, const std::string& key, float& outValue)
{
	const std::string value = IniFileHelper::readValue(iniPath, section, key);
	if (value.empty()) return false;
	try {
		outValue = std::stof(value);
	}
	catch (...) {
		return false;
	}
	return true;
}

static bool writeIniInt(const std::string& iniPath, const std::string& section, const std::string& key, int value)
{
	return IniFileHelper::writeValue(iniPath, section, key, std::to_string(value));
}

static bool readIniInt(const std::string& iniPath, const std::string& section, const std::string& key, int& outValue)
{
	const std::string value = IniFileHelper::readValue(iniPath, section, key);
	if (value.empty()) return false;
	try {
		outValue = std::stoi(value);
	}
	catch (...) {
		return false;
	}
	return true;
}

static bool writeIniBool(const std::string& iniPath, const std::string& section, const std::string& key, bool value)
{
	return IniFileHelper::writeValue(iniPath, section, key, value ? "1" : "0");
}

static bool readIniBool(const std::string& iniPath, const std::string& section, const std::string& key, bool& outValue)
{
	std::string value = IniFileHelper::readValue(iniPath, section, key);
	if (value.empty()) return false;
	std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
	if (value == "1" || value == "true" || value == "on") {
		outValue = true;
		return true;
	}
	if (value == "0" || value == "false" || value == "off") {
		outValue = false;
		return true;
	}
	return false;
}

struct ViewerSettingsState
{
	Camera1::CameraState cameraState{};
	int cameraIndex = 0;
	int animationIndex = 0;
	std::string modelFileName;
	bool modelGlb = false;
	glm::vec2 floorScaleXZ = glm::vec2(2.0f, 2.0f);
	float floorYOffset = 0.0f;
	bool wireframe = false;
	std::string enviromentName;
	bool showEnviromentMap = true;
	bool enviromentBlur = false;
	int enviromentRotation = 0;
	float envIntensity = 1.0f;
	int toneMap = TONEMAP_KHR_PBR_NEUTRAL;
	int debugChannel = DEBUG_NONE;
	int useIbl = 1;
	int usePunctual = 1;
	bool smaaEnabled = true;
	int shadowMode = SHADOW_MODE_VSM;
	int shadowPcfQuality = SHADOW_PCF_QUALITY_MEDIUM;
	uint32_t shadowCascadeCount = SHADOW_CASCADE_MAX;
	float shadowSplitLambda = 0.6f;
	float shadowMaxDistance = 20.0f;
	bool shadowMaxDistanceAuto = true;
	bool shadowTexelSnapping = true;
	bool shadowZHysteresis = true;
	float shadowBias = 0.0008f;
	float shadowNormalBias = 0.0020f;
	glm::vec4 shadowCascadeBiasScale = glm::vec4(1.0f);
	float shadowRpdb = 1.0f;
	float shadowPcfRadius = 1.0f;
	float shadowVsmMinVariance = 0.00002f;
	float shadowVsmLightBleedReduction = 0.2f;
	float shadowZDeadZoneRatio = 0.0025f;
	float shadowZNearTightenRatio = 0.03f;
	float shadowZFarTightenRatio = 0.05f;
	float shadowZNearTightenMinStep = 0.02f;
	float shadowZFarTightenMinStep = 0.04f;
	int lightCount = 0;
	std::array<Light, LIGHT_COUNT> lights{};
};

static bool captureViewerSettings(const VulkanGLTFSampleViewer& viewer, ViewerSettingsState& outState)
{
	if (!viewer.userCamera_ || !viewer.lightMgr_) return false;
	if (!viewer.userCamera_->saveCurrentState(outState.cameraState)) return false;

	outState.cameraIndex = viewer.userCamera_->getCurrentIndex();
	outState.animationIndex = viewer.model_ ? viewer.model_->getAnimationIndex() : 0;
	outState.modelFileName = viewer.modelFilleName_;
	outState.modelGlb = viewer.modelGlb_;
	outState.floorScaleXZ = viewer.floorScaleXZ_;
	outState.floorYOffset = viewer.floorYOffset_;
	outState.wireframe = viewer.wireframe_;
	outState.enviromentName = viewer.enviromentName_;
	outState.showEnviromentMap = viewer.showEnviromentMap_;
	outState.enviromentBlur = viewer.enviroment_ ? viewer.enviroment_->environmentBlur : false;
	outState.enviromentRotation = viewer.enviroment_ ? viewer.enviroment_->environmentRotation : 0;
	outState.envIntensity = viewer.enviroment_ ? viewer.enviroment_->envIntensity : 1.0f;
	outState.toneMap = viewer.constantValue_.toneMap();
	outState.debugChannel = viewer.constantValue_.debugChannel();
	outState.useIbl = viewer.constantValue_.useIbl();
	outState.usePunctual = viewer.constantValue_.usePunctual();
	outState.smaaEnabled = viewer.smaaEnabled_;
	outState.shadowMode = viewer.constantValue_.shadowMode();
	outState.shadowPcfQuality = viewer.lightMgr_->params.u_ShadowPcfQuality;
	outState.shadowCascadeCount = viewer.shadowPass_.cascadeCount;
	outState.shadowSplitLambda = viewer.shadowPass_.splitLambda;
	outState.shadowMaxDistance = viewer.shadowPass_.maxDistance;
	outState.shadowMaxDistanceAuto = viewer.shadowMaxDistanceAuto_;
	outState.shadowTexelSnapping = viewer.shadowTexelSnapping_;
	outState.shadowZHysteresis = viewer.shadowZHysteresis_;
	outState.shadowBias = viewer.lightMgr_->params.u_ShadowBias;
	outState.shadowNormalBias = viewer.lightMgr_->params.u_ShadowNormalBias;
	outState.shadowCascadeBiasScale = viewer.lightMgr_->params.u_ShadowCascadeBiasScale;
	outState.shadowRpdb = viewer.lightMgr_->params.u_ShadowRpdb;
	outState.shadowPcfRadius = viewer.lightMgr_->params.u_ShadowPcfRadius;
	outState.shadowVsmMinVariance = viewer.lightMgr_->params.u_ShadowVsmMinVariance;
	outState.shadowVsmLightBleedReduction = viewer.lightMgr_->params.u_ShadowVsmLightBleedReduction;
	outState.shadowZDeadZoneRatio = viewer.shadowZDeadZoneRatio_;
	outState.shadowZNearTightenRatio = viewer.shadowZNearTightenRatio_;
	outState.shadowZFarTightenRatio = viewer.shadowZFarTightenRatio_;
	outState.shadowZNearTightenMinStep = viewer.shadowZNearTightenMinStep_;
	outState.shadowZFarTightenMinStep = viewer.shadowZFarTightenMinStep_;
	outState.lightCount = std::clamp(viewer.lightMgr_->params.u_LightCount, 0, LIGHT_COUNT);
	for (int i = 0; i < outState.lightCount; ++i) {
		outState.lights[i] = viewer.lightMgr_->params.u_Lights[i];
	}
	return true;
}

static bool applyViewerSettings(VulkanGLTFSampleViewer& viewer, const ViewerSettingsState& state)
{
	if (!viewer.userCamera_ || !viewer.lightMgr_) return false;

	viewer.modelFilleName_ = state.modelFileName;
	viewer.modelGlb_ = state.modelGlb;
	viewer.floorScaleXZ_ = state.floorScaleXZ;
	viewer.floorYOffset_ = state.floorYOffset;
	viewer.wireframe_ = state.wireframe;
	viewer.enviromentName_ = state.enviromentName;
	viewer.showEnviromentMap_ = state.showEnviromentMap;
	if (viewer.enviroment_) {
		viewer.enviroment_->environmentBlur = state.enviromentBlur;
		viewer.enviroment_->environmentRotation = state.enviromentRotation;
		viewer.enviroment_->envIntensity = state.envIntensity;
	}
	viewer.constantValue_.toneMap() = state.toneMap;
	viewer.constantValue_.debugChannel() = state.debugChannel;
	viewer.constantValue_.useIbl() = state.useIbl;
	viewer.constantValue_.usePunctual() = state.usePunctual;
	viewer.smaaEnabled_ = state.smaaEnabled;
	viewer.constantValue_.shadowMode() = state.shadowMode;
	viewer.lightMgr_->params.u_ShadowPcfQuality = state.shadowPcfQuality;
	viewer.shadowPass_.cascadeCount = std::clamp(state.shadowCascadeCount, 1u, uint32_t(SHADOW_CASCADE_MAX));
	viewer.shadowPass_.splitLambda = state.shadowSplitLambda;
	viewer.shadowPass_.maxDistance = std::max(1.0f, state.shadowMaxDistance);
	viewer.shadowMaxDistanceAuto_ = state.shadowMaxDistanceAuto;
	viewer.shadowTexelSnapping_ = state.shadowTexelSnapping;
	viewer.shadowZHysteresis_ = state.shadowZHysteresis;
	viewer.lightMgr_->params.u_ShadowBias = state.shadowBias;
	viewer.lightMgr_->params.u_ShadowNormalBias = state.shadowNormalBias;
	viewer.lightMgr_->params.u_ShadowCascadeBiasScale = state.shadowCascadeBiasScale;
	viewer.lightMgr_->params.u_ShadowRpdb = state.shadowRpdb;
	viewer.lightMgr_->params.u_ShadowPcfRadius = state.shadowPcfRadius;
	viewer.lightMgr_->params.u_ShadowVsmMinVariance = state.shadowVsmMinVariance;
	viewer.lightMgr_->params.u_ShadowVsmLightBleedReduction = state.shadowVsmLightBleedReduction;
	viewer.shadowZDeadZoneRatio_ = state.shadowZDeadZoneRatio;
	viewer.shadowZNearTightenRatio_ = state.shadowZNearTightenRatio;
	viewer.shadowZFarTightenRatio_ = state.shadowZFarTightenRatio;
	viewer.shadowZNearTightenMinStep_ = state.shadowZNearTightenMinStep;
	viewer.shadowZFarTightenMinStep_ = state.shadowZFarTightenMinStep;
	viewer.lightMgr_->params.u_LightCount = std::clamp(state.lightCount, 0, LIGHT_COUNT);
	for (int i = 0; i < viewer.lightMgr_->params.u_LightCount; ++i) {
		viewer.lightMgr_->params.u_Lights[i] = state.lights[i];
	}

	const int cameraNameCount = static_cast<int>(viewer.userCamera_->getCameraNames().size());
	const int cameraIndex = (cameraNameCount > 0) ? std::clamp(state.cameraIndex, 0, cameraNameCount - 1) : 0;
	viewer.userCamera_->setCurrentIndex(cameraIndex);
	if (!viewer.userCamera_->loadCurrentState(state.cameraState)) return false;

	if (viewer.model_) {
		const auto animationNames = viewer.model_->getAnimationNames();
		if (!animationNames.empty()) {
			const int animationIndex = std::clamp(state.animationIndex, 0, static_cast<int>(animationNames.size()) - 1);
			viewer.model_->setAnimationIndex(animationIndex);
		}
	}
	return true;
}

static bool saveSettingsStateToIni(const std::string& iniPath, const ViewerSettingsState& state)
{
	bool ok = true;
	ok = ok && IniFileHelper::writeValue(iniPath, "Settings", "format_version", "2");
	ok = ok && IniFileHelper::writeValue(iniPath, "Model", "model_file", state.modelFileName);
	ok = ok && writeIniBool(iniPath, "Model", "model_glb", state.modelGlb);
	ok = ok && writeIniFloat(iniPath, "Model", "floor_scale_x", state.floorScaleXZ.x);
	ok = ok && writeIniFloat(iniPath, "Model", "floor_scale_z", state.floorScaleXZ.y);
	ok = ok && writeIniFloat(iniPath, "Model", "floor_y_offset", state.floorYOffset);
	ok = ok && writeIniInt(iniPath, "Model", "animation_index", state.animationIndex);

	ok = ok && writeIniBool(iniPath, "Rendering", "wireframe", state.wireframe);
	ok = ok && IniFileHelper::writeValue(iniPath, "Rendering", "enviroment_name", state.enviromentName);
	ok = ok && writeIniBool(iniPath, "Rendering", "show_enviroment_map", state.showEnviromentMap);
	ok = ok && writeIniBool(iniPath, "Rendering", "enviroment_blur", state.enviromentBlur);
	ok = ok && writeIniInt(iniPath, "Rendering", "enviroment_rotation", state.enviromentRotation);
	ok = ok && writeIniFloat(iniPath, "Rendering", "env_intensity", state.envIntensity);
	ok = ok && writeIniInt(iniPath, "Rendering", "tone_map", state.toneMap);
	ok = ok && writeIniInt(iniPath, "Rendering", "debug_channel", state.debugChannel);
	ok = ok && writeIniInt(iniPath, "Rendering", "use_ibl", state.useIbl);
	ok = ok && writeIniInt(iniPath, "Rendering", "use_punctual", state.usePunctual);
	ok = ok && writeIniBool(iniPath, "Rendering", "smaa_enabled", state.smaaEnabled);

	ok = ok && writeIniInt(iniPath, "Shadow", "shadow_mode", state.shadowMode);
	ok = ok && writeIniInt(iniPath, "Shadow", "shadow_pcf_quality", state.shadowPcfQuality);
	ok = ok && writeIniInt(iniPath, "Shadow", "cascade_count", int(state.shadowCascadeCount));
	ok = ok && writeIniFloat(iniPath, "Shadow", "split_lambda", state.shadowSplitLambda);
	ok = ok && writeIniFloat(iniPath, "Shadow", "max_distance", state.shadowMaxDistance);
	ok = ok && writeIniBool(iniPath, "Shadow", "max_distance_auto", state.shadowMaxDistanceAuto);
	ok = ok && writeIniBool(iniPath, "Shadow", "texel_snapping", state.shadowTexelSnapping);
	ok = ok && writeIniBool(iniPath, "Shadow", "z_hysteresis", state.shadowZHysteresis);
	ok = ok && writeIniFloat(iniPath, "Shadow", "bias", state.shadowBias);
	ok = ok && writeIniFloat(iniPath, "Shadow", "normal_bias", state.shadowNormalBias);
	ok = ok && writeIniFloat(iniPath, "Shadow", "normal_bias_near_scale", state.shadowCascadeBiasScale.x);
	ok = ok && writeIniFloat(iniPath, "Shadow", "normal_bias_far_scale", state.shadowCascadeBiasScale.y);
	ok = ok && writeIniFloat(iniPath, "Shadow", "rpdb", state.shadowRpdb);
	ok = ok && writeIniFloat(iniPath, "Shadow", "rpdb_near_scale", state.shadowCascadeBiasScale.z);
	ok = ok && writeIniFloat(iniPath, "Shadow", "rpdb_far_scale", state.shadowCascadeBiasScale.w);
	ok = ok && writeIniFloat(iniPath, "Shadow", "pcf_radius", state.shadowPcfRadius);
	ok = ok && writeIniFloat(iniPath, "Shadow", "vsm_min_variance", state.shadowVsmMinVariance);
	ok = ok && writeIniFloat(iniPath, "Shadow", "vsm_light_bleed", state.shadowVsmLightBleedReduction);
	ok = ok && writeIniFloat(iniPath, "Shadow", "z_dead_zone_ratio", state.shadowZDeadZoneRatio);
	ok = ok && writeIniFloat(iniPath, "Shadow", "z_near_tighten_ratio", state.shadowZNearTightenRatio);
	ok = ok && writeIniFloat(iniPath, "Shadow", "z_far_tighten_ratio", state.shadowZFarTightenRatio);
	ok = ok && writeIniFloat(iniPath, "Shadow", "z_near_tighten_min_step", state.shadowZNearTightenMinStep);
	ok = ok && writeIniFloat(iniPath, "Shadow", "z_far_tighten_min_step", state.shadowZFarTightenMinStep);

	ok = ok && writeIniInt(iniPath, "Camera", "camera_index", state.cameraIndex);
	ok = ok && writeIniFloat(iniPath, "Camera", "position_x", state.cameraState.position.x);
	ok = ok && writeIniFloat(iniPath, "Camera", "position_y", state.cameraState.position.y);
	ok = ok && writeIniFloat(iniPath, "Camera", "position_z", state.cameraState.position.z);
	ok = ok && writeIniFloat(iniPath, "Camera", "direction_x", state.cameraState.direction.x);
	ok = ok && writeIniFloat(iniPath, "Camera", "direction_y", state.cameraState.direction.y);
	ok = ok && writeIniFloat(iniPath, "Camera", "direction_z", state.cameraState.direction.z);
	ok = ok && writeIniFloat(iniPath, "Camera", "up_x", state.cameraState.up.x);
	ok = ok && writeIniFloat(iniPath, "Camera", "up_y", state.cameraState.up.y);
	ok = ok && writeIniFloat(iniPath, "Camera", "up_z", state.cameraState.up.z);
	ok = ok && writeIniFloat(iniPath, "Camera", "near", state.cameraState.nearClip);
	ok = ok && writeIniFloat(iniPath, "Camera", "far", state.cameraState.farClip);
	ok = ok && writeIniFloat(iniPath, "Camera", "fov", state.cameraState.fov);
	ok = ok && writeIniFloat(iniPath, "Camera", "aspect", state.cameraState.aspect);
	ok = ok && writeIniFloat(iniPath, "Camera", "distance", state.cameraState.distance);
	ok = ok && writeIniFloat(iniPath, "Camera", "base_distance", state.cameraState.baseDistance);
	ok = ok && writeIniFloat(iniPath, "Camera", "exposure", state.cameraState.exposure);

	ok = ok && writeIniInt(iniPath, "Lights", "light_count", state.lightCount);
	for (int i = 0; i < state.lightCount; ++i) {
		const std::string keyPrefix = "light_" + std::to_string(i) + "_";
		const Light& light = state.lights[i];
		ok = ok && writeIniInt(iniPath, "Lights", keyPrefix + "type", light.type);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "color_x", light.color.x);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "color_y", light.color.y);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "color_z", light.color.z);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "intensity", light.intensity);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "position_x", light.position.x);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "position_y", light.position.y);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "position_z", light.position.z);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "range", light.range);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "direction_x", light.direction.x);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "direction_y", light.direction.y);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "direction_z", light.direction.z);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "inner_cone_cos", light.innerConeCos);
		ok = ok && writeIniFloat(iniPath, "Lights", keyPrefix + "outer_cone_cos", light.outerConeCos);
	}
	return ok;
}

static bool loadSettingsStateFromIni(const std::string& iniPath, ViewerSettingsState& outState)
{
	const std::string formatVersion = IniFileHelper::readValue(iniPath, "Settings", "format_version");
	if (formatVersion.empty()) return false;

	auto readOptFloat = [&](const std::string& section, const std::string& key, float& target) {
		float value = 0.0f;
		if (readIniFloat(iniPath, section, key, value)) target = value;
	};
	auto readOptInt = [&](const std::string& section, const std::string& key, int& target) {
		int value = 0;
		if (readIniInt(iniPath, section, key, value)) target = value;
	};
	auto readOptBool = [&](const std::string& section, const std::string& key, bool& target) {
		bool value = false;
		if (readIniBool(iniPath, section, key, value)) target = value;
	};
	auto readOptString = [&](const std::string& section, const std::string& key, std::string& target) {
		const std::string value = IniFileHelper::readValue(iniPath, section, key);
		if (!value.empty()) target = value;
	};

	readOptString("Model", "model_file", outState.modelFileName);
	readOptBool("Model", "model_glb", outState.modelGlb);
	readOptFloat("Model", "floor_scale_x", outState.floorScaleXZ.x);
	readOptFloat("Model", "floor_scale_z", outState.floorScaleXZ.y);
	readOptFloat("Model", "floor_y_offset", outState.floorYOffset);
	readOptInt("Model", "animation_index", outState.animationIndex);

	readOptBool("Rendering", "wireframe", outState.wireframe);
	readOptString("Rendering", "enviroment_name", outState.enviromentName);
	readOptBool("Rendering", "show_enviroment_map", outState.showEnviromentMap);
	readOptBool("Rendering", "enviroment_blur", outState.enviromentBlur);
	readOptInt("Rendering", "enviroment_rotation", outState.enviromentRotation);
	readOptFloat("Rendering", "env_intensity", outState.envIntensity);
	readOptInt("Rendering", "tone_map", outState.toneMap);
	readOptInt("Rendering", "debug_channel", outState.debugChannel);
	readOptInt("Rendering", "use_ibl", outState.useIbl);
	readOptInt("Rendering", "use_punctual", outState.usePunctual);
	readOptBool("Rendering", "smaa_enabled", outState.smaaEnabled);

	readOptInt("Shadow", "shadow_mode", outState.shadowMode);
	readOptInt("Shadow", "shadow_pcf_quality", outState.shadowPcfQuality);
	int cascadeCount = int(outState.shadowCascadeCount);
	readOptInt("Shadow", "cascade_count", cascadeCount);
	outState.shadowCascadeCount = std::clamp(cascadeCount, 1, SHADOW_CASCADE_MAX);
	readOptFloat("Shadow", "split_lambda", outState.shadowSplitLambda);
	readOptFloat("Shadow", "max_distance", outState.shadowMaxDistance);
	readOptBool("Shadow", "max_distance_auto", outState.shadowMaxDistanceAuto);
	readOptBool("Shadow", "texel_snapping", outState.shadowTexelSnapping);
	readOptBool("Shadow", "z_hysteresis", outState.shadowZHysteresis);
	readOptFloat("Shadow", "bias", outState.shadowBias);
	readOptFloat("Shadow", "normal_bias", outState.shadowNormalBias);
	readOptFloat("Shadow", "normal_bias_near_scale", outState.shadowCascadeBiasScale.x);
	readOptFloat("Shadow", "normal_bias_far_scale", outState.shadowCascadeBiasScale.y);
	readOptFloat("Shadow", "rpdb", outState.shadowRpdb);
	readOptFloat("Shadow", "rpdb_near_scale", outState.shadowCascadeBiasScale.z);
	readOptFloat("Shadow", "rpdb_far_scale", outState.shadowCascadeBiasScale.w);
	readOptFloat("Shadow", "pcf_radius", outState.shadowPcfRadius);
	readOptFloat("Shadow", "vsm_min_variance", outState.shadowVsmMinVariance);
	readOptFloat("Shadow", "vsm_light_bleed", outState.shadowVsmLightBleedReduction);
	readOptFloat("Shadow", "z_dead_zone_ratio", outState.shadowZDeadZoneRatio);
	readOptFloat("Shadow", "z_near_tighten_ratio", outState.shadowZNearTightenRatio);
	readOptFloat("Shadow", "z_far_tighten_ratio", outState.shadowZFarTightenRatio);
	readOptFloat("Shadow", "z_near_tighten_min_step", outState.shadowZNearTightenMinStep);
	readOptFloat("Shadow", "z_far_tighten_min_step", outState.shadowZFarTightenMinStep);

	readOptInt("Camera", "camera_index", outState.cameraIndex);
	readOptFloat("Camera", "position_x", outState.cameraState.position.x);
	readOptFloat("Camera", "position_y", outState.cameraState.position.y);
	readOptFloat("Camera", "position_z", outState.cameraState.position.z);
	readOptFloat("Camera", "direction_x", outState.cameraState.direction.x);
	readOptFloat("Camera", "direction_y", outState.cameraState.direction.y);
	readOptFloat("Camera", "direction_z", outState.cameraState.direction.z);
	readOptFloat("Camera", "up_x", outState.cameraState.up.x);
	readOptFloat("Camera", "up_y", outState.cameraState.up.y);
	readOptFloat("Camera", "up_z", outState.cameraState.up.z);
	readOptFloat("Camera", "near", outState.cameraState.nearClip);
	readOptFloat("Camera", "far", outState.cameraState.farClip);
	readOptFloat("Camera", "fov", outState.cameraState.fov);
	readOptFloat("Camera", "aspect", outState.cameraState.aspect);
	readOptFloat("Camera", "distance", outState.cameraState.distance);
	readOptFloat("Camera", "base_distance", outState.cameraState.baseDistance);
	readOptFloat("Camera", "exposure", outState.cameraState.exposure);

	readOptInt("Lights", "light_count", outState.lightCount);
	outState.lightCount = std::clamp(outState.lightCount, 0, LIGHT_COUNT);
	for (int i = 0; i < outState.lightCount; ++i) {
		const std::string keyPrefix = "light_" + std::to_string(i) + "_";
		readOptInt("Lights", keyPrefix + "type", outState.lights[i].type);
		readOptFloat("Lights", keyPrefix + "color_x", outState.lights[i].color.x);
		readOptFloat("Lights", keyPrefix + "color_y", outState.lights[i].color.y);
		readOptFloat("Lights", keyPrefix + "color_z", outState.lights[i].color.z);
		readOptFloat("Lights", keyPrefix + "intensity", outState.lights[i].intensity);
		readOptFloat("Lights", keyPrefix + "position_x", outState.lights[i].position.x);
		readOptFloat("Lights", keyPrefix + "position_y", outState.lights[i].position.y);
		readOptFloat("Lights", keyPrefix + "position_z", outState.lights[i].position.z);
		readOptFloat("Lights", keyPrefix + "range", outState.lights[i].range);
		readOptFloat("Lights", keyPrefix + "direction_x", outState.lights[i].direction.x);
		readOptFloat("Lights", keyPrefix + "direction_y", outState.lights[i].direction.y);
		readOptFloat("Lights", keyPrefix + "direction_z", outState.lights[i].direction.z);
		readOptFloat("Lights", keyPrefix + "inner_cone_cos", outState.lights[i].innerConeCos);
		readOptFloat("Lights", keyPrefix + "outer_cone_cos", outState.lights[i].outerConeCos);
	}
	return true;
}

static bool handleSaveSettingsToIni(VulkanGLTFSampleViewer& viewer, std::string& outStatus)
{
	ViewerSettingsState currentState{};
	if (!captureViewerSettings(viewer, currentState)) {
		outStatus = "Settings capture failed.";
		return false;
	}

	std::string initPath;
	ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastSettingsFile", initPath);
	if (initPath.empty()) initPath = "settings_state.ini";
	const std::string savePath = SaveCameraIniFileDialog(initPath);
	if (savePath.empty()) {
		outStatus = "Settings save canceled.";
		return false;
	}

	if (!saveSettingsStateToIni(savePath, currentState)) {
		outStatus = "Settings INI write failed.";
		return false;
	}

	outStatus = "Settings saved to INI.";
	ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "LastSettingsFile", savePath);
	return true;
}

static bool handleLoadSettingsFromIni(VulkanGLTFSampleViewer& viewer, std::string& outStatus)
{
	std::string initPath;
	ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastSettingsFile", initPath);
	if (initPath.empty()) initPath = "settings_state.ini";
	const std::string loadPath = OpenCameraIniFileDialog(initPath);
	if (loadPath.empty()) {
		outStatus = "Settings load canceled.";
		return false;
	}

	ViewerSettingsState loadedState{};
	if (!captureViewerSettings(viewer, loadedState)) {
		outStatus = "Settings capture failed.";
		return false;
	}
	if (!loadSettingsStateFromIni(loadPath, loadedState)) {
		outStatus = "Settings INI parse failed.";
		return false;
	}
	if (!applyViewerSettings(viewer, loadedState)) {
		outStatus = "Settings apply failed.";
		return false;
	}
	if (!viewer.reloadEnviroment()) {
		outStatus = "Settings loaded but environment reload failed.";
		return false;
	}

	outStatus = "Settings loaded from INI.";
	ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "LastSettingsFile", loadPath);
	return true;
}

static std::map<int, std::string> sDebugChannels =
{
	{DEBUG_NONE, "None"},
	{DEBUG_DIFFUSE, "Diffuse"},
	{DEBUG_UV_0, "UV 0"},
	{DEBUG_UV_1, "UV 1"},

	{DEBUG_NORMAL_TEXTURE, "Normal Texture"},
	{DEBUG_GEOMETRY_NORMAL, "Geometry Normal"},
	{DEBUG_GEOMETRY_TANGENT, "Geometry Tangent"},
	{DEBUG_GEOMETRY_BITANGENT, "Geometry Bitangent"},
	{DEBUG_SHADING_NORMAL, "Shading Normal"},

	{DEBUG_ALPHA, "Alpha"},
	{DEBUG_OCCLUSION, "Occlusion"},
	{DEBUG_EMISSIVE, "Emissive"},

	{DEBUG_METALLIC, "Metallic"},
	{DEBUG_ROUGHNESS, "Roughness"},
	{DEBUG_BASE_COLOR, "Base Color"},

	{DEBUG_CLEARCOAT_FACTOR, "Clearcoat Factor"},
	{DEBUG_CLEARCOAT_ROUGHNESS, "Clearcoat Roughness"},
	{DEBUG_CLEARCOAT_NORMAL, "Clearcoat Normal"},

	{DEBUG_SHEEN_COLOR, "Sheen Color"},
	{DEBUG_SHEEN_ROUGHNESS, "Sheen Roughness"},

	{DEBUG_TRANSMISSION_FACTOR, "Transmission Factor"},
	{DEBUG_VOLUME_THICKNESS, "Volume Thickness"},

	{DEBUG_IRIDESCENCE_FACTOR, "Iridescence Factor"},
	{DEBUG_IRIDESCENCE_THICKNESS, "Iridescence Thickness"},

	{DEBUG_ANISOTROPIC_STRENGTH, "Anisotropic Strength"},
	{DEBUG_ANISOTROPIC_DIRECTION, "Anisotropic Direction"},

	{DEBUG_DIFFUSE_TRANSMISSION_FACTOR, "Diffuse Transmission Factor"},
	{DEBUG_DIFFUSE_TRANSMISSION_COLOR_FACTOR, "Diffuse Transmission Color Factor"},

	{DEBUG_IBL_DIFFUSE, "IBL Diffuse"},
	{DEBUG_IBL_SPECULAR_TRANSMISSION, "IBL Specular Transmission"},
	{DEBUG_IBL_SPECULAR_METAL, "IBL Specular Metal"},
	{DEBUG_IBL_SPECULAR_DIELECTRIC, "IBL Specular Dielectric"},
	{DEBUG_IBL_BRDF_METAL, "IBL BRDF Metal"},
	{DEBUG_IBL_BRDF_DIELECTRIC, "IBL BRDF Dielectric"},
	{DEBUG_IBL_BRDF_CLEARCOAT, "IBL BRDF ClearCoat"},
	{DEBUG_IBL_SHEEN, "IBL Sheen"},
	{DEBUG_IBL_SHEEN_LIGHT, "IBL Sheen Light"},
	{DEBUG_IBL_SHEEN_BRDF_POINT, "IBL Sheen BRDF Point"},
	{DEBUG_IBL_SHEEN_BRDF, "IBL Sheen BRDF"},

	{DEBUG_VECTOR_V, "Vector V"},
	{DEBUG_VECTOR_L, "Vector L"},
	{DEBUG_SHADOW_CASCADE, "Shadow Cascade"},
	{DEBUG_SHADOW_RESULT, "Shadow Result"},
	{DEBUG_SHADOW_MAP_CASCADE_0, "Shadow Map C0"},
	{DEBUG_SHADOW_MAP_CASCADE_1, "Shadow Map C1"},
	{DEBUG_SHADOW_MAP_CASCADE_2, "Shadow Map C2"},
	{DEBUG_SHADOW_MAP_CASCADE_3, "Shadow Map C3"},
	{DEBUG_SMAA_SCENE, "SMAA Scene"},
	{DEBUG_SMAA_EDGE, "SMAA Edge"},
	{DEBUG_SMAA_BLEND, "SMAA Blend"},
	{DEBUG_SMAA_FINAL, "SMAA Final"},
};
static std::map<int, std::string> sToneMappings =
{
	{TONEMAP_KHR_PBR_NEUTRAL, "Neutral"},
	{TONEMAP_ACES_HILL_EXPOSURE_BOOST, "ACES Filmic(Hill Exposure Boost)"},
	{TONEMAP_ACES_NARKOWICZ, "ACES Filmic(Narkowicz)"},
	{TONEMAP_ACES_HILL, "ACES Filmic(Hill)"},
	{TONEMAP_LINEAR, "None(Linear)"}
};
static std::map<int, std::string> sShadowModes =
{
	{SHADOW_MODE_NONE, "None"},
	{SHADOW_MODE_PCF, "PCF"},
	{SHADOW_MODE_VSM, "VSM"},
	{SHADOW_MODE_SIMPLE, "Simple"}
};
static std::map<int, std::string> sShadowPcfQuality =
{
	{SHADOW_PCF_QUALITY_LOW, "Low"},
	{SHADOW_PCF_QUALITY_MEDIUM, "Medium"},
	{SHADOW_PCF_QUALITY_HIGH, "High"}
};
static std::map<int, std::string> sLightTypes =
{
	{LightType_Directional, "Directional"},
	{LightType_Point, "Point"},
	{LightType_Spot, "Spot"},
};
static std::map<int, std::string> sDegreeMappings =
{
	{90,  "+Z"},
	{180, "-X"},
	{270, "-Z"},
	{0,   "+X"}
};
static std::vector<std::string> sModelAssets = 
{
	"ToyCar",
	"BoxAnimated",
	"BrainStem",
	"BusterDrone",
	"CesiumMan",
	"CesiumMilkTruck",
	"FlightHelmet",
	"Suzanne",
	"Sponza",
	"MetalRoughSpheres",
	"MetalRoughSpheresNoTextures",
	"DragonAttenuation",
	"GlamVelvetSofa",
	"IridescenceLamp",
	"IridescentDishWithOlives",
	"LightsPunctualLamp",
	"MaterialsVariantsShoe",
	"MosquitoInAmber",
	"SheenChair",
	"SheenCloth",
	"AttenuationTest",
	"EnvironmentTest"
};

struct MaterialTextureSlotUiConfig
{
	int binding = MTL_TEX_BASE_COLOR_BINDING;
	const char* label = "";
};

struct UvTransformState
{
	glm::vec2 translate = glm::vec2(0.0f);
	glm::vec2 scale = glm::vec2(1.0f);
	float rotationRad = 0.0f;
};

static AnimatedModel* findSceneModelById(VulkanGLTFSampleViewer& viewer, const gltfviewer::Uuid& modelId)
{
	for (auto& modelHandle : viewer.sceneModels_) {
		AnimatedModel* model = modelHandle.get();
		if (!model) continue;
		if (model->id_ == modelId) return model;
	}
	return nullptr;
}

static int findTextureGlobalIndexById(const SceneManager& sceneManager, const gltfviewer::Uuid& textureId)
{
	const auto& textures = sceneManager.textureArray().textures();
	for (int i = 0; i < static_cast<int>(textures.size()); ++i) {
		if (textures[i].id == textureId) return i;
	}
	return -1;
}

static int mapLocalTextureIndexToGlobal(const AnimatedModel& model, const SceneManager& sceneManager, int localIndex)
{
	if (localIndex < 0 || localIndex >= static_cast<int>(model.textures_.size())) return -1;
	const HTexture& textureHandle = model.textures_[localIndex];
	if (!textureHandle) return -1;
	return findTextureGlobalIndexById(sceneManager, textureHandle.id());
}

static int mapGlobalTextureIndexToLocal(const AnimatedModel& model, const SceneManager& sceneManager, int globalIndex)
{
	if (globalIndex < 0) return -1;
	const auto& allTextures = sceneManager.textureArray().textures();
	if (globalIndex >= static_cast<int>(allTextures.size())) return -1;

	const gltfviewer::Uuid& targetTextureId = allTextures[globalIndex].id;
	for (int localIndex = 0; localIndex < static_cast<int>(model.textures_.size()); ++localIndex) {
		const HTexture& textureHandle = model.textures_[localIndex];
		if (!textureHandle) continue;
		if (textureHandle.id() == targetTextureId) return localIndex;
	}
	return -1;
}

static std::string extractTextureNameFromPath(const std::string& path)
{
	if (path.empty()) return {};
	std::filesystem::path fsPath(path);
	if (!fsPath.has_filename()) return path;
	return fsPath.filename().string();
}

static std::string getTextureDebugNameFromLocal(const AnimatedModel& model, int localIndex)
{
	if (localIndex < 0 || localIndex >= static_cast<int>(model.textures_.size())) return {};
	const HTexture& textureHandle = model.textures_[localIndex];
	if (!textureHandle) return {};
	const vks::Texture2D* texture = textureHandle.get();
	if (!texture) return {};
	return texture->debugName;
}

static std::string getTextureDebugNameFromGlobal(const SceneManager& sceneManager, int globalIndex)
{
	const auto& textures = sceneManager.textureArray().textures();
	if (globalIndex < 0 || globalIndex >= static_cast<int>(textures.size())) return {};
	return textures[globalIndex].debugName;
}

static std::string buildTextureUiLabel(const std::string& textureName, int localIndex, int globalIndex)
{
	std::string name = textureName;
	if (name.empty()) name = "Texture";
	if (localIndex >= 0) name += " [L" + std::to_string(localIndex) + "]";
	if (globalIndex >= 0) name += " [G" + std::to_string(globalIndex) + "]";
	return name;
}

static UvTransformState decomposeUvTransform(const glm::mat3& uvTransform)
{
	UvTransformState result{};
	result.translate = glm::vec2(uvTransform[2][0], uvTransform[2][1]);

	const glm::vec2 axisX(uvTransform[0][0], uvTransform[0][1]);
	const glm::vec2 axisY(uvTransform[1][0], uvTransform[1][1]);
	float scaleX = glm::length(axisX);
	float scaleY = glm::length(axisY);
	if (scaleX < 1e-6f) scaleX = 1.0f;
	if (scaleY < 1e-6f) scaleY = 1.0f;
	result.scale = glm::vec2(scaleX, scaleY);
	result.rotationRad = std::atan2(axisX.y, axisX.x);
	return result;
}

static glm::mat3 composeUvTransform(const UvTransformState& state)
{
	const float s = std::sin(state.rotationRad);
	const float c = std::cos(state.rotationRad);
	const glm::mat3 mRotation = glm::mat3(
		c, -s, 0.0f,
		s, c, 0.0f,
		0.0f, 0.0f, 1.0f);
	const glm::mat3 mScale = glm::mat3(
		state.scale.x, 0.0f, 0.0f,
		0.0f, state.scale.y, 0.0f,
		0.0f, 0.0f, 1.0f);
	const glm::mat3 mTranslation = glm::mat3(
		1.0f, 0.0f, 0.0f,
		0.0f, 1.0f, 0.0f,
		state.translate.x, state.translate.y, 1.0f);
	return mTranslation * mRotation * mScale;
}

static bool drawUvSetSelector(int bindingIdx, MaterialProperties& editedProperties)
{
	const int values[3] = { -2, 0, 1 };
	int currentValue = editedProperties.params.getSamplerUVSet(bindingIdx);
	int currentIndex = 0;
	for (int i = 0; i < 3; ++i) {
		if (values[i] == currentValue) {
			currentIndex = i;
			break;
		}
	}
	if (!ImGui::Combo("UV Set", &currentIndex, "Disabled\0UV0\0UV1\0")) return false;
	editedProperties.params.getSamplerUVSet(bindingIdx) = values[std::clamp(currentIndex, 0, 2)];
	return true;
}

static bool drawMaterialTextureSlotEditor(
	VulkanGLTFSampleViewer& viewer,
	AnimatedModel& selectedModel,
	MaterialProperties& editedProperties,
	const MaterialTextureSlotUiConfig& slotConfig,
	bool& outTextureBindingChanged)
{
	if (!viewer.sceneManager_) return false;

	bool edited = false;
	const int bindingIdx = slotConfig.binding - MATERIAL_TEXTURE_FIRST_BINDING;
	if (bindingIdx < 0 || bindingIdx >= MATERIAL_TEXTURE_COUNT) return false;

	ImGui::PushID(slotConfig.binding);
	if (ImGui::TreeNode(slotConfig.label)) {
		int localTextureIndex = editedProperties.textureIndexs[bindingIdx];
		const int globalTexIndexFromParams = editedProperties.params.getSamplerTexIndex(bindingIdx);
		const bool slotEnabled = editedProperties.params.getSamplerUVSet(bindingIdx) >= 0;
		if ((localTextureIndex < 0 || localTextureIndex >= static_cast<int>(selectedModel.textures_.size())) && slotEnabled && globalTexIndexFromParams >= 0) {
			const int recoveredLocalIndex = mapGlobalTextureIndexToLocal(selectedModel, *viewer.sceneManager_, globalTexIndexFromParams);
			if (recoveredLocalIndex >= 0) {
				localTextureIndex = recoveredLocalIndex;
				editedProperties.textureIndexs[bindingIdx] = recoveredLocalIndex;
			}
		}
		if (localTextureIndex >= static_cast<int>(selectedModel.textures_.size())) localTextureIndex = -1;
		int globalTextureIndex = mapLocalTextureIndexToGlobal(selectedModel, *viewer.sceneManager_, localTextureIndex);
		if (localTextureIndex >= 0 && globalTextureIndex >= 0 && editedProperties.params.getSamplerTexIndex(bindingIdx) != globalTextureIndex) {
			editedProperties.params.getSamplerTexIndex(bindingIdx) = globalTextureIndex;
			edited = true;
		}

		std::string preview = "None";
		if (localTextureIndex >= 0) {
			preview = buildTextureUiLabel(getTextureDebugNameFromLocal(selectedModel, localTextureIndex), localTextureIndex, globalTextureIndex);
		}
		else if (slotEnabled && globalTexIndexFromParams >= 0) {
			preview = buildTextureUiLabel(getTextureDebugNameFromGlobal(*viewer.sceneManager_, globalTexIndexFromParams), -1, globalTexIndexFromParams);
		}

		if (ImGui::BeginCombo("Texture", preview.c_str())) {
			bool isSelectedNone = (localTextureIndex < 0);
			if (ImGui::Selectable("None", isSelectedNone)) {
				editedProperties.textureIndexs[bindingIdx] = -1;
				editedProperties.params.getSamplerUVSet(bindingIdx) = -2;
				editedProperties.params.getSamplerTexIndex(bindingIdx) = 0;
				edited = true;
				outTextureBindingChanged = true;
			}
			for (int i = 0; i < static_cast<int>(selectedModel.textures_.size()); ++i) {
				const int mappedGlobal = mapLocalTextureIndexToGlobal(selectedModel, *viewer.sceneManager_, i);
				std::string itemLabel = buildTextureUiLabel(getTextureDebugNameFromLocal(selectedModel, i), i, mappedGlobal);
				const bool isSelected = (i == localTextureIndex);
				if (ImGui::Selectable(itemLabel.c_str(), isSelected)) {
					editedProperties.textureIndexs[bindingIdx] = i;
					editedProperties.params.getSamplerUVSet(bindingIdx) = std::max(editedProperties.params.getSamplerUVSet(bindingIdx), 0);
					editedProperties.params.getSamplerTexIndex(bindingIdx) = std::max(mappedGlobal, 0);
					edited = true;
					outTextureBindingChanged = true;
				}
				if (isSelected) ImGui::SetItemDefaultFocus();
			}
			ImGui::EndCombo();
		}

		if (ImGui::Button("Browse...")) {
			std::string initPath;
			ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastTextureFile", initPath);
			if (initPath.empty()) initPath = viewer.modelFilleName_;
			const std::string texturePath = OpenTextureFileDialog(initPath);
			if (!texturePath.empty()) {
				vks::Texture2D newTexture;
				const bool loaded = newTexture.loadFromFile(
					texturePath,
					VK_FORMAT_R8G8B8A8_UNORM,
					viewer.vulkanDevice,
					viewer.getGraphicsQueue(),
					VK_IMAGE_USAGE_SAMPLED_BIT,
					VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
				if (loaded) {
					newTexture.id = createResourceUuid();
					newTexture.debugName = extractTextureNameFromPath(texturePath);
					const gltfviewer::Uuid textureId = newTexture.id;
					std::vector<vks::Texture2D> texturesToAppend;
					texturesToAppend.push_back(std::move(newTexture));
					const uint32_t globalIndex = viewer.sceneManager_->textureArray().append(std::move(texturesToAppend));

					selectedModel.textures_.emplace_back(viewer.sceneManager_.get(), textureId);
					const int newLocalIndex = static_cast<int>(selectedModel.textures_.size()) - 1;
					editedProperties.textureIndexs[bindingIdx] = newLocalIndex;
					editedProperties.params.getSamplerUVSet(bindingIdx) = std::max(editedProperties.params.getSamplerUVSet(bindingIdx), 0);
					editedProperties.params.getSamplerTexIndex(bindingIdx) = static_cast<int>(globalIndex);
					edited = true;
					outTextureBindingChanged = true;
					ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "LastTextureFile", texturePath);
				}
				else {
					viewer.materialEditor_.setStatusMessage("Texture load failed");
				}
			}
		}

		edited |= drawUvSetSelector(bindingIdx, editedProperties);

		UvTransformState uvState = decomposeUvTransform(glm::mat3(editedProperties.params.getSamplerUVTransform(bindingIdx)));
		float rotationDeg = glm::degrees(uvState.rotationRad);
		bool uvEdited = false;
		uvEdited |= ImGui::DragFloat2("UV Translate", &uvState.translate.x, 0.001f, -16.0f, 16.0f, "%.4f");
		uvEdited |= ImGui::DragFloat2("UV Scale", &uvState.scale.x, 0.001f, -16.0f, 16.0f, "%.4f");
		uvEdited |= ImGui::DragFloat("UV Rotate (deg)", &rotationDeg, 0.1f, -360.0f, 360.0f, "%.2f");
		if (uvEdited) {
			uvState.rotationRad = glm::radians(rotationDeg);
			editedProperties.params.getSamplerUVTransform(bindingIdx) = composeUvTransform(uvState);
			edited = true;
		}

		ImGui::TreePop();
	}
	ImGui::PopID();
	return edited;
}

static void DrawCurrentMaterialWindow(VulkanGLTFSampleViewer& viewer)
{
	const MaterialPickSelection& selection = viewer.materialEditor_.selection();
	const float windowX = std::max(10.0f, float(viewer.width) - 380.0f);
	ImGui::SetNextWindowPos(ImVec2(windowX, 10.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowSize(ImVec2(380.0f, 680.0f), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowBgAlpha(0.9f);
	if (!ImGui::Begin("Current Material")) {
		ImGui::End();
		return;
	}

	ImGui::TextUnformatted("Alt + Left Click to pick material");
	if (!selection.status.empty()) ImGui::TextWrapped("%s", selection.status.c_str());
	if (!selection.hasSelection) {
		ImGui::End();
		return;
	}

	ImGui::Separator();
	const char* modelName = selection.modelName.empty() ? "<unnamed>" : selection.modelName.c_str();
	const char* materialName = selection.materialName.empty() ? "<unnamed>" : selection.materialName.c_str();
	ImGui::Text("Model: %s", modelName);
	ImGui::Text("Material: %s", materialName);
	ImGui::Text("Node Index: %d", selection.nodeIndex);
	ImGui::Text("Primitive Index: %d", selection.primitiveIndex);
	ImGui::Text("Primitive Material Index: %d", selection.primitiveMaterialIndex);
	ImGui::Text("Hit Distance: %.4f", selection.hitDistance);
	if (selection.usedSkinFallback) ImGui::TextUnformatted("Path: AABB Fallback (Skinned)");
	else if (selection.usedTrianglePrecision) ImGui::TextUnformatted("Path: Triangle Precise");

	if (!viewer.sceneManager_) {
		ImGui::End();
		return;
	}

	Material* selectedMaterial = viewer.materialEditor_.resolveSelectedMaterial(*viewer.sceneManager_);
	if (!selectedMaterial) {
		ImGui::TextUnformatted("Material reference is no longer valid.");
		ImGui::End();
		return;
	}

	MaterialProperties editedProperties = selectedMaterial->properties;
	bool edited = false;
	bool textureBindingChanged = false;
	AnimatedModel* selectedModel = findSceneModelById(viewer, selection.modelId);

	auto drawTextureSlot = [&](int binding, const char* label) {
		if (!selectedModel) return false;
		MaterialTextureSlotUiConfig slotConfig{};
		slotConfig.binding = binding;
		slotConfig.label = label;
		return drawMaterialTextureSlotEditor(viewer, *selectedModel, editedProperties, slotConfig, textureBindingChanged);
	};

	if (ImGui::CollapsingHeader("Base PBR", ImGuiTreeNodeFlags_DefaultOpen)) {
		edited |= drawTextureSlot(MTL_TEX_BASE_COLOR_BINDING, "BaseColor Texture");
		edited |= ImGui::ColorEdit4("Base Color Factor", &editedProperties.params.u_BaseColorFactor.x);

		edited |= drawTextureSlot(MTL_TEX_NORMAL_BINDING, "Normal Texture");
		edited |= ImGui::SliderFloat("Normal Scale", &editedProperties.params.u_NormalScale, 0.0f, 8.0f, "%.3f");

		edited |= drawTextureSlot(MTL_TEX_METALLIC_ROUGHNESS_BINDING, "MetallicRoughness Texture");
		edited |= ImGui::SliderFloat("Metallic Factor", &editedProperties.params.u_MetallicFactor, 0.0f, 1.0f, "%.3f");
		edited |= ImGui::SliderFloat("Roughness Factor", &editedProperties.params.u_RoughnessFactor, 0.0f, 1.0f, "%.3f");

		edited |= ImGui::SliderFloat("IOR", &editedProperties.params.u_Ior, 1.0f, 3.0f, "%.3f");

		edited |= drawTextureSlot(MTL_TEX_OCCLUSION_BINDING, "Occlusion Texture");
		edited |= ImGui::SliderFloat("Occlusion Strength", &editedProperties.params.u_OcclusionStrength, 0.0f, 1.0f, "%.3f");

		int alphaModeUi = editedProperties.params.u_AlphaMode;
		const int alphaModeNamesToValues[] = { ALPHAMODE_OPAQUE, ALPHAMODE_MASK, ALPHAMODE_BLEND };
		int alphaModeUiIndex = 0;
		for (int i = 0; i < 3; ++i) {
			if (alphaModeNamesToValues[i] == alphaModeUi) {
				alphaModeUiIndex = i;
				break;
			}
		}
		if (ImGui::Combo("Alpha Mode", &alphaModeUiIndex, "Opaque\0Mask\0Blend\0")) {
			editedProperties.params.u_AlphaMode = alphaModeNamesToValues[std::clamp(alphaModeUiIndex, 0, 2)];
			edited = true;
		}
		edited |= ImGui::SliderFloat("Alpha Cutoff", &editedProperties.params.u_AlphaCutoff, 0.0f, 1.0f, "%.3f");
		edited |= ImGui::Checkbox("Double Sided", &editedProperties.doubleSided);
	}

	if (ImGui::CollapsingHeader("Emission", ImGuiTreeNodeFlags_DefaultOpen)) {
		edited |= drawTextureSlot(MTL_TEX_EMISSIVE_BINDING, "Emissive Texture");
		edited |= ImGui::ColorEdit3("Emissive Factor", &editedProperties.params.u_EmissiveFactor.x);
		edited |= ImGui::DragFloat("Emissive Strength", &editedProperties.params.u_EmissiveStrength, 0.05f, 0.0f, 100.0f, "%.3f");
	}

	if (ImGui::CollapsingHeader("Sheen")) {
		edited |= drawTextureSlot(MTL_TEX_SHEEN_COLOR_BINDING, "Sheen Color Texture");
		edited |= ImGui::ColorEdit3("Sheen Color", &editedProperties.params.u_SheenColorFactor.x);
		edited |= drawTextureSlot(MTL_TEX_SHEEN_ROUGHNESS_BINDING, "Sheen Roughness Texture");
		edited |= ImGui::SliderFloat("Sheen Roughness", &editedProperties.params.u_SheenRoughnessFactor, 0.0f, 1.0f, "%.3f");
	}

	if (ImGui::CollapsingHeader("Clearcoat")) {
		edited |= drawTextureSlot(MTL_TEX_CLEARCOAT_BINDING, "Clearcoat Texture");
		edited |= ImGui::SliderFloat("Clearcoat Factor", &editedProperties.params.u_ClearcoatFactor, 0.0f, 1.0f, "%.3f");
		edited |= drawTextureSlot(MTL_TEX_CLEARCOAT_ROUGHNESS_BINDING, "Clearcoat Roughness Texture");
		edited |= ImGui::SliderFloat("Clearcoat Roughness", &editedProperties.params.u_ClearcoatRoughnessFactor, 0.0f, 1.0f, "%.3f");
		edited |= drawTextureSlot(MTL_TEX_CLEARCOAT_NORMAL_BINDING, "Clearcoat Normal Texture");
		edited |= ImGui::SliderFloat("Clearcoat Normal Scale", &editedProperties.params.u_ClearcoatNormalScale, 0.0f, 8.0f, "%.3f");
	}

	if (ImGui::CollapsingHeader("Transmission")) {
		edited |= drawTextureSlot(MTL_TEX_TRANSMISSION_BINDING, "Transmission Texture");
		edited |= ImGui::SliderFloat("Transmission Factor", &editedProperties.params.u_TransmissionFactor, 0.0f, 1.0f, "%.3f");
		edited |= drawTextureSlot(MTL_TEX_DIFFUSE_TRANSIMISSION_BINDING, "Diffuse Transmission Texture");
		edited |= ImGui::SliderFloat("Diffuse Transmission Factor", &editedProperties.params.u_DiffuseTransmissionFactor, 0.0f, 1.0f, "%.3f");
		edited |= drawTextureSlot(MTL_TEX_DIFFUSE_TRANSIMISSION_COLOR_BINDING, "Diffuse Transmission Color Texture");
		edited |= ImGui::ColorEdit3("Diffuse Transmission Color", &editedProperties.params.u_DiffuseTransmissionColorFactor.x);
		edited |= drawTextureSlot(MTL_TEX_THICKNESS_BINDING, "Thickness Texture");
		edited |= ImGui::SliderFloat("Thickness Factor", &editedProperties.params.u_ThicknessFactor, 0.0f, 1.0f, "%.3f");
		edited |= ImGui::ColorEdit3("Attenuation Color", &editedProperties.params.u_AttenuationColor.x);
		edited |= ImGui::DragFloat("Attenuation Distance", &editedProperties.params.u_AttenuationDistance, 0.1f, 0.0f, 10000.0f, "%.3f");
	}

	if (ImGui::CollapsingHeader("Iridescence")) {
		edited |= ImGui::SliderFloat("Iridescence IOR", &editedProperties.params.u_IridescenceIor, 1.0f, 3.0f, "%.3f");
		edited |= drawTextureSlot(MTL_TEX_IRIDESCENE_BINDING, "Iridescence Texture");
		edited |= ImGui::SliderFloat("Iridescence Factor", &editedProperties.params.u_IridescenceFactor, 0.0f, 1.0f, "%.3f");
		edited |= drawTextureSlot(MTL_TEX_IRIDESCENE_THICKNESS_BINDING, "Iridescence Thickness Texture");
		edited |= ImGui::DragFloat("Iridescence Thickness Min", &editedProperties.params.u_IridescenceThicknessMinimum, 1.0f, 0.0f, 2000.0f, "%.1f");
		edited |= ImGui::DragFloat("Iridescence Thickness Max", &editedProperties.params.u_IridescenceThicknessMaximum, 1.0f, 0.0f, 2000.0f, "%.1f");
		if (editedProperties.params.u_IridescenceThicknessMaximum < editedProperties.params.u_IridescenceThicknessMinimum) {
			editedProperties.params.u_IridescenceThicknessMaximum = editedProperties.params.u_IridescenceThicknessMinimum;
			edited = true;
		}
	}

	if (ImGui::CollapsingHeader("Anisotropy")) {
		edited |= drawTextureSlot(MTL_TEX_ANISOTROPY_BINDING, "Anisotropy Texture");
		edited |= ImGui::DragFloat3("Anisotropy Vector", &editedProperties.params.u_Anisotropy.x, 0.01f, -1.0f, 1.0f, "%.3f");
		edited |= ImGui::DragFloat("Dispersion", &editedProperties.params.u_Dispersion, 0.001f, 0.0f, 1.0f, "%.4f");
	}

	if (ImGui::CollapsingHeader("Specular")) {
		edited |= drawTextureSlot(MTL_TEX_SPECULAR_BINDING, "Specular Texture");
		edited |= ImGui::SliderFloat("Specular Factor", &editedProperties.params.u_SpecularFactor, 0.0f, 2.0f, "%.3f");
		edited |= drawTextureSlot(MTL_TEX_SPECULAR_COLOR_BINDING, "Specular Color Texture");
		edited |= ImGui::ColorEdit3("Specular Color", &editedProperties.params.u_SpecularColorFactor.x);
	}

	if (!selectedModel) {
		ImGui::Separator();
		ImGui::TextUnformatted("Model reference invalid, texture binding edit disabled.");
	}

	if (edited) {
		bool alphaModeChanged = false;
		if (viewer.materialEditor_.applySelectedMaterialProperties(*viewer.sceneManager_, editedProperties, alphaModeChanged)) {
			if (selectedModel) {
				std::vector<VkWriteDescriptorSet> writeDescriptorSet;
				viewer.sceneManager_->materialArray().uploadDescriptorSet2GpuForModel(*selectedModel, writeDescriptorSet);
				if (!writeDescriptorSet.empty()) {
					vkUpdateDescriptorSets(viewer.getVkDevice(), static_cast<uint32_t>(writeDescriptorSet.size()), writeDescriptorSet.data(), 0, nullptr);
				}
			}
			if (alphaModeChanged) viewer.sceneManager_->markGdrStaticDirty();
			if (viewer.gpuDrivenResources_ && viewer.gpuDrivenResources_->isReady()) {
				if (textureBindingChanged) viewer.gpuDrivenResources_->rebuildStaticResources(*viewer.sceneManager_, viewer.sceneModels_);
				else viewer.gpuDrivenResources_->refreshMaterialArray(*viewer.sceneManager_);
			}
			viewer.materialEditor_.setStatusMessage(textureBindingChanged ? "Material and texture updated" : "Material updated");
		}
	}

	ImGui::End();
}

void VulkanGLTFSampleViewer::OnUpdateUIOverlay(vks::UIOverlay* overlay)
{
	materialEditor_.invalidateIfModelMissing(sceneModels_);
	if (sceneManager_) materialEditor_.invalidateIfMaterialMissing(*sceneManager_);
	refreshEnvironmentAssetList();
	cameraFixed_ = ui.visible && ImGui::GetIO().WantCaptureMouse;
	int enviromentIndex, enviromentIndexOld;
	enviromentIndex = enviromentIndexOld = getIndex(enviromentDisplayNames_, enviromentName_);

	bool isGlb = modelGlb_;
	int modelIndex, modelIndexOld;
	modelIndex = modelIndexOld = getIndex(sModelAssets, modelFilleName_);
	const glm::vec2 floorScaleXZOld = floorScaleXZ_;
	const float floorYOffsetOld = floorYOffset_;
	const bool oldShadowTexelSnapping = shadowTexelSnapping_;
	const bool oldShadowZHysteresis = shadowZHysteresis_;
	const uint32_t oldShadowCascadeCount = shadowPass_.cascadeCount;
	const float oldShadowSplitLambda = shadowPass_.splitLambda;
	const float oldShadowMaxDistance = shadowPass_.maxDistance;
	const bool oldShadowMaxDistanceAuto = shadowMaxDistanceAuto_;
	const float oldShadowZDeadZoneRatio = shadowZDeadZoneRatio_;
	const float oldShadowZNearTightenRatio = shadowZNearTightenRatio_;
	const float oldShadowZFarTightenRatio = shadowZFarTightenRatio_;
	const float oldShadowZNearTightenMinStep = shadowZNearTightenMinStep_;
	const float oldShadowZFarTightenMinStep = shadowZFarTightenMinStep_;
	const bool oldSmaaEnabled = smaaEnabled_;
	const std::string oldIblPanoramaPath = envIblPanoramaPath_;
	const EnvironmentIblBakeConfig oldIblBakeConfig = envIblBakeConfig_;
	int animationIndex = model_->getAnimationIndex();
	int cameraIndex = userCamera_->getCurrentIndex();
	ConstantValue oldConstantValue = constantValue_;

	if (overlay->header("Model"))
	{
		ImGui_Combo("Model", vector2map(sModelAssets), modelIndex);
		overlay->checkBox("glTF-Binary", &isGlb);
	#ifdef _WIN32
		if (ImGui::Button("Open Model File...")) {
			std::string initPath;
			ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastModelFile", initPath);
			if (initPath.empty()) initPath = modelFilleName_.empty() ? getModelAssetPath() : modelFilleName_;
			std::string picked = OpenModelFileDialog(initPath);
			if (!picked.empty()) {
				modelFilleName_ = picked;
				isGlb = modelGlb_ = (vks::tools::getFileNameExtension(picked) == "glb");
				modelIndex = modelIndexOld;
				if (reloadModel()) {
					ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "LastModelFile", picked);
				}
			}
		}
	#endif
		if (!modelFilleName_.empty()) ImGui::TextWrapped("Model: %s", modelFilleName_.c_str());
		ImGui::DragFloat2("Floor Scale XZ", &floorScaleXZ_.x, 0.01f, 0.1f, 64.0f, "%.2f");
		ImGui::DragFloat("Floor Y Offset", &floorYOffset_, 0.001f, -1.0f, 1.0f, "%.3f");
		ImGui_Combo("Animations", vector2map(model_->getAnimationNames()), animationIndex);
	}

	if (overlay->header("Rendering"))
	{
		overlay->checkBox("Wireframe", &wireframe_);
		if (!enviromentDisplayNames_.empty()) ImGui_Combo("Environment", vector2map(enviromentDisplayNames_), enviromentIndex);
		else ImGui::TextUnformatted("Environment: <none>");
		overlay->checkBox("Show EnviromentMap", &showEnviromentMap_);
		overlay->checkBox("Blur Enviroment", &enviroment_->environmentBlur);
		ImGui_Combo("EnviromentMap Rotation", sDegreeMappings, enviroment_->environmentRotation);

		ImGui::Separator();
		ImGui::TextUnformatted("Environment IBL Bake");
		if (ImGui::Button("Open Panorama...")) {
			std::string initPath;
			ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastPanoramaFile", initPath);
			if (initPath.empty()) initPath = envIblPanoramaPath_.empty() ? getEnviromentAssetPath() : envIblPanoramaPath_;
			const std::string panoramaPath = OpenPanoramaFileDialog(initPath);
			if (!panoramaPath.empty()) {
				envIblPanoramaPath_ = panoramaPath;
				ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "LastPanoramaFile", panoramaPath);
			}
		}
		ImGui::SameLine();
		const bool isBakeBusy = envIblBaker_.isBusy();
		if (ImGui::Button("Bake & Use")) {
			if (!isBakeBusy) startEnvironmentBake(envIblPanoramaPath_, true);
		}
		if (!envIblPanoramaPath_.empty()) ImGui::TextWrapped("Panorama: %s", envIblPanoramaPath_.c_str());
		int iblBakeResolution = static_cast<int>(envIblBakeConfig_.cubemapResolution);
		int iblBakeSamples = static_cast<int>(envIblBakeConfig_.sampleCount);
		int iblBakeMipCount = static_cast<int>(envIblBakeConfig_.mipmapCount);
		if (ImGui::SliderInt("IBL Bake Resolution", &iblBakeResolution, 64, 1024)) envIblBakeConfig_.cubemapResolution = static_cast<uint32_t>(std::max(1, iblBakeResolution));
		if (ImGui::SliderInt("IBL Bake Samples", &iblBakeSamples, 32, 4096)) envIblBakeConfig_.sampleCount = static_cast<uint32_t>(std::max(1, iblBakeSamples));
		if (ImGui::SliderInt("IBL Bake Mip Count", &iblBakeMipCount, 0, 10)) envIblBakeConfig_.mipmapCount = static_cast<uint32_t>(std::max(0, iblBakeMipCount));
		ImGui::SliderFloat("IBL Bake LOD Bias", &envIblBakeConfig_.lodBias, -4.0f, 4.0f, "%.2f");
		ImGui::Text("IBL Bake State: %s", envIblBaker_.getStateText().c_str());
		if (!envIblStatus_.empty()) ImGui::TextWrapped("IBL Bake Message: %s", envIblStatus_.c_str());

		overlay->checkBox("Enable IBL", &constantValue_.useIbl());
		ImGui::SliderFloat("IBL Intensity", &enviroment_->envIntensity, 0.01f, 100.0f, "%.2f", 10);
		overlay->checkBox("Enable Punctual", &constantValue_.usePunctual());

		ImGui_Combo("Cameras", vector2map(userCamera_->getCameraNames()), cameraIndex);
		if (ImGui::Button("Save Settings...")) {
			if (handleSaveSettingsToIni(*this, cameraStateStatus_)) savedCameraStateValid_ = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Load Settings...")) {
			if (handleLoadSettingsFromIni(*this, cameraStateStatus_)) {
				savedCameraStateValid_ = true;
				for (auto& valid : shadowPass_.zHysteresisValidByCascade) {
					valid = false;
				}
			}
		}
		if (!cameraStateStatus_.empty()) {
			ImGui::TextUnformatted(cameraStateStatus_.c_str());
		}
		ImGui::SliderFloat("Exposure", &userCamera_->Exposure, 0.001f, 64.0f, "%.2f", 2);
		ImGui_Combo("Tone Map", sToneMappings, constantValue_.toneMap());
		overlay->checkBox("Enable SMAA", &smaaEnabled_);
		ImGui::InputText("Shader Macros", shaderMacroInput_.data(), shaderMacroInput_.size());
		ImGui::SameLine();
		if (ImGui::Button("Apply Macros")) {
			ShaderMacros parsedMacros;
			if (ParseShaderMacros(shaderMacroInput_.data(), parsedMacros, shaderMacroError_)) {
				modelShaderMacros_ = parsedMacros;
				skyboxShaderMacros_ = parsedMacros;
				shaderMacroError_.clear();
				destroyRenderGraph();
				preparePipelines();
				syncAllFlightFrameResources();
			}
		}
		if (!shaderMacroError_.empty()) {
			ImGui::TextColored(ImVec4(1, 0.3f, 0.3f, 1), "%s", shaderMacroError_.c_str());
		}
		if (pipelineMgr_) {
			const GLTFPipelineCacheStats& stats = pipelineMgr_->getPipelineCacheStats();
			ImGui::Text("PSO(Model): L%u M%u C%u", stats.modelLive, stats.modelMiss, stats.modelCreate);
			ImGui::Text("PSO(Sky): L%u M%u C%u", stats.skyboxLive, stats.skyboxMiss, stats.skyboxCreate);
		}
		if (gpuDrivenResources_) {
			const GpuDrivenResources::PipelineCacheStats& gdrStats = gpuDrivenResources_->getPipelineCacheStats();
			ImGui::Text("PSO(GDR): L%u M%u C%u S%u", gdrStats.graphicsLive, gdrStats.graphicsMiss, gdrStats.graphicsCreate, gdrStats.shadowCreate);
		}
		ImGui_ScrollView("Debug Channel", ImVec2(200, 200), sDebugChannels, constantValue_.debugChannel());
	}
	if (overlay->header("Shadow"))
	{
		ImGui_Combo("Shadow Mode", sShadowModes, constantValue_.shadowMode());
		ImGui_Combo("Shadow PCF Quality", sShadowPcfQuality, lightMgr_->params.u_ShadowPcfQuality);
		int shadowCascadeCount = static_cast<int>(shadowPass_.cascadeCount);
		ImGui::SliderInt("Shadow Cascades", &shadowCascadeCount, 1, SHADOW_CASCADE_MAX);
		shadowPass_.cascadeCount = static_cast<uint32_t>(shadowCascadeCount);
		ImGui::SliderFloat("Shadow Split Lambda", &shadowPass_.splitLambda, 0.0f, 1.0f, "%.2f", 10);
		overlay->checkBox("Auto Shadow Max Distance", &shadowMaxDistanceAuto_);
		if (shadowMaxDistanceAuto_) {
			ImGui::Text("Auto Estimate: %.2f", shadowMaxDistanceAutoValue_);
			ImGui::SliderFloat("Shadow Max Distance Cap", &shadowPass_.maxDistance, 1.0f, 1000.0f, "%.1f", 10);
			ImGui::Text("Applied (capped): %.2f", std::min(shadowMaxDistanceAutoValue_, std::max(1.0f, shadowPass_.maxDistance)));
		}
		else ImGui::SliderFloat("Shadow Max Distance", &shadowPass_.maxDistance, 1.0f, 1000.0f, "%.1f", 10);
		ImGui::SliderFloat("Shadow Bias", &lightMgr_->params.u_ShadowBias, 0.0f, 0.01f, "%.5f", 10);
		ImGui::SliderFloat("Shadow NormalBias", &lightMgr_->params.u_ShadowNormalBias, 0.0f, 0.05f, "%.4f", 10);
		ImGui::SliderFloat("NormalBias Near Scale", &lightMgr_->params.u_ShadowCascadeBiasScale.x, 0.0f, 4.0f, "%.3f", 10);
		ImGui::SliderFloat("NormalBias Far Scale", &lightMgr_->params.u_ShadowCascadeBiasScale.y, 0.0f, 4.0f, "%.3f", 10);
		ImGui::SliderFloat("Shadow RPDB", &lightMgr_->params.u_ShadowRpdb, 0.0f, 4.0f, "%.3f", 10);
		ImGui::SliderFloat("RPDB Near Scale", &lightMgr_->params.u_ShadowCascadeBiasScale.z, 0.0f, 4.0f, "%.3f", 10);
		ImGui::SliderFloat("RPDB Far Scale", &lightMgr_->params.u_ShadowCascadeBiasScale.w, 0.0f, 4.0f, "%.3f", 10);
		ImGui::SliderFloat("Shadow PCF Radius", &lightMgr_->params.u_ShadowPcfRadius, 0.0f, 4.0f, "%.2f", 10);
		ImGui::SliderFloat("VSM Min Variance", &lightMgr_->params.u_ShadowVsmMinVariance, 0.000001f, 0.01f, "%.6f", 10);
		ImGui::SliderFloat("VSM Light Bleed", &lightMgr_->params.u_ShadowVsmLightBleedReduction, 0.0f, 1.0f, "%.3f", 10);
		overlay->checkBox("Shadow Texel Snapping", &shadowTexelSnapping_);
		overlay->checkBox("Shadow Z Hysteresis", &shadowZHysteresis_);
		if (shadowZHysteresis_) {
			ImGui::SliderFloat("Shadow Z DeadZone", &shadowZDeadZoneRatio_, 0.0f, 0.02f, "%.4f", 10);
			ImGui::SliderFloat("Shadow Z Near Tighten", &shadowZNearTightenRatio_, 0.0f, 0.2f, "%.3f", 10);
			ImGui::SliderFloat("Shadow Z Far Tighten", &shadowZFarTightenRatio_, 0.0f, 0.2f, "%.3f", 10);
			ImGui::SliderFloat("Shadow Z Near MinStep", &shadowZNearTightenMinStep_, 0.0f, 0.5f, "%.3f", 10);
			ImGui::SliderFloat("Shadow Z Far MinStep", &shadowZFarTightenMinStep_, 0.0f, 0.5f, "%.3f", 10);
		}
	}
	if (overlay->header("Lights"))
	{
		int lightCount = std::clamp(lightMgr_->params.u_LightCount, 0, LIGHT_COUNT);
		ImGui::SliderInt("Light Count", &lightCount, 0, LIGHT_COUNT);
		lightMgr_->params.u_LightCount = lightCount;
		for (int i = 0; i < lightCount; ++i)
		{
			Light& light = lightMgr_->params.u_Lights[i];
			const std::string nodeName = "Light " + std::to_string(i);
			if (ImGui::TreeNode(nodeName.c_str()))
			{
				int lightType = light.type;
				ImGui_Combo("Type##L" + std::to_string(i), sLightTypes, lightType);
				light.type = lightType;

				ImGui::ColorEdit3(("Color##L" + std::to_string(i)).c_str(), &light.color.x);
				ImGui::DragFloat(("Intensity##L" + std::to_string(i)).c_str(), &light.intensity, 0.05f, 0.0f, 1000.0f, "%.3f");

				if (light.type == LightType_Directional)
				{
					ImGui::DragFloat3(("Direction##L" + std::to_string(i)).c_str(), &light.direction.x, 0.01f, -1.0f, 1.0f, "%.3f");
					if (glm::length(light.direction) > 1e-5f) light.direction = glm::normalize(light.direction);
				}
				if (light.type == LightType_Point || light.type == LightType_Spot)
				{
					ImGui::DragFloat3(("Position##L" + std::to_string(i)).c_str(), &light.position.x, 0.05f, -1000.0f, 1000.0f, "%.3f");
					ImGui::DragFloat(("Range##L" + std::to_string(i)).c_str(), &light.range, 0.05f, 0.0f, 10000.0f, "%.3f");
				}
				if (light.type == LightType_Spot)
				{
					ImGui::DragFloat3(("Direction##S" + std::to_string(i)).c_str(), &light.direction.x, 0.01f, -1.0f, 1.0f, "%.3f");
					if (glm::length(light.direction) > 1e-5f) light.direction = glm::normalize(light.direction);
					ImGui::SliderFloat(("InnerConeCos##L" + std::to_string(i)).c_str(), &light.innerConeCos, 0.0f, 1.0f, "%.3f", 10);
					ImGui::SliderFloat(("OuterConeCos##L" + std::to_string(i)).c_str(), &light.outerConeCos, 0.0f, 1.0f, "%.3f", 10);
					light.innerConeCos = std::max(light.innerConeCos, light.outerConeCos);
				}
				ImGui::TreePop();
			}
		}
	}

	if (oldConstantValue != constantValue_)
	{
		waitRenderGraphRunnablesIdle();
		destroyRenderGraph();
		
		preparePipelines();
		syncAllFlightFrameResources();
	}
	if (oldSmaaEnabled != smaaEnabled_) {
		waitRenderGraphRunnablesIdle();
		destroyRenderGraph();

		if (smaaEnabled_) createSmaaPassResources();
		else smaaPass_.destroy(device, descriptorPool);
		syncAllFlightFrameResources();
	}
	if (userCamera_->getCurrentIndex() != cameraIndex)
	{
		userCamera_->setCurrentIndex(cameraIndex);
	}
	if (model_->getAnimationIndex() != animationIndex)
	{
		model_->setAnimationIndex(animationIndex);
	}
	if (oldShadowTexelSnapping != shadowTexelSnapping_ ||
		oldShadowZHysteresis != shadowZHysteresis_ ||
		oldShadowCascadeCount != shadowPass_.cascadeCount ||
		oldShadowSplitLambda != shadowPass_.splitLambda ||
		oldShadowMaxDistanceAuto != shadowMaxDistanceAuto_ ||
		oldShadowMaxDistance != shadowPass_.maxDistance ||
		oldShadowZDeadZoneRatio != shadowZDeadZoneRatio_ ||
		oldShadowZNearTightenRatio != shadowZNearTightenRatio_ ||
		oldShadowZFarTightenRatio != shadowZFarTightenRatio_ ||
		oldShadowZNearTightenMinStep != shadowZNearTightenMinStep_ ||
		oldShadowZFarTightenMinStep != shadowZFarTightenMinStep_) {
		for (auto& valid : shadowPass_.zHysteresisValidByCascade) valid = false;
		ImGuiIOHelper::writeBoolApp("GLTFSampleViewer", "ShadowMaxDistanceAuto", shadowMaxDistanceAuto_);
		ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "ShadowMaxDistance", std::to_string(shadowPass_.maxDistance));
	}
	if (enviromentIndex != enviromentIndexOld)
	{
		if (!enviromentDisplayNames_.empty() && enviromentIndex >= 0 && enviromentIndex < static_cast<int>(enviromentDisplayNames_.size())) {
			enviromentName_ = enviromentDisplayNames_[enviromentIndex];
			reloadEnviroment();
		}
	}
	if (modelIndex != modelIndexOld || isGlb != modelGlb_ || floorScaleXZ_ != floorScaleXZOld || floorYOffset_ != floorYOffsetOld)
	{
		if (modelIndex != modelIndexOld || isGlb != modelGlb_) {
			modelFilleName_ = sModelAssets[modelIndex];
			modelGlb_ = isGlb;
		}
		reloadModel();
	}
	if (oldIblPanoramaPath != envIblPanoramaPath_) {
		ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "IblBakePanoramaPath", envIblPanoramaPath_);
	}
	if (oldIblBakeConfig.cubemapResolution != envIblBakeConfig_.cubemapResolution) {
		ImGuiIOHelper::writeIntApp("GLTFSampleViewer", "IblBakeResolution", static_cast<int>(envIblBakeConfig_.cubemapResolution));
	}
	if (oldIblBakeConfig.sampleCount != envIblBakeConfig_.sampleCount) {
		ImGuiIOHelper::writeIntApp("GLTFSampleViewer", "IblBakeSampleCount", static_cast<int>(envIblBakeConfig_.sampleCount));
	}
	if (oldIblBakeConfig.mipmapCount != envIblBakeConfig_.mipmapCount) {
		ImGuiIOHelper::writeIntApp("GLTFSampleViewer", "IblBakeMipCount", static_cast<int>(envIblBakeConfig_.mipmapCount));
	}
	if (oldIblBakeConfig.outputFormat != envIblBakeConfig_.outputFormat) {
		ImGuiIOHelper::writeIntApp("GLTFSampleViewer", "IblBakeOutputFormat", static_cast<int>(envIblBakeConfig_.outputFormat));
	}
	if (oldIblBakeConfig.lodBias != envIblBakeConfig_.lodBias) {
		ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "IblBakeLodBias", std::to_string(envIblBakeConfig_.lodBias));
	}
	if (overlay->header("Validation"))
	{
		const auto oldValidation = settings;
		ImGui::TextWrapped("Restart required to apply validation settings.");
		overlay->checkBox("Enable Validation Layer", &settings.validation);
		overlay->checkBox("GPU Assisted", &settings.validationGpuAssisted);
		overlay->checkBox("GPU Assisted Reserve Binding", &settings.validationGpuAssistedReserveBinding);
		overlay->checkBox("Synchronization", &settings.validationSync);
		overlay->checkBox("Best Practices", &settings.validationBestPractices);
		overlay->checkBox("Debug Printf", &settings.validationDebugPrintf);
		
		if (oldValidation.validation != settings.validation ||
			oldValidation.validationGpuAssisted != settings.validationGpuAssisted ||
			oldValidation.validationGpuAssistedReserveBinding != settings.validationGpuAssistedReserveBinding ||
			oldValidation.validationSync != settings.validationSync ||
			oldValidation.validationBestPractices != settings.validationBestPractices ||
			oldValidation.validationDebugPrintf != settings.validationDebugPrintf) {
			const std::string section = "Validation";
			ImGuiIOHelper::writeBoolApp(section, "Enable", settings.validation);
			ImGuiIOHelper::writeBoolApp(section, "GpuAssisted", settings.validationGpuAssisted);
			ImGuiIOHelper::writeBoolApp(section, "GpuAssistedReserveBinding", settings.validationGpuAssistedReserveBinding);
			ImGuiIOHelper::writeBoolApp(section, "Sync", settings.validationSync);
			ImGuiIOHelper::writeBoolApp(section, "BestPractices", settings.validationBestPractices);
			ImGuiIOHelper::writeBoolApp(section, "DebugPrintf", settings.validationDebugPrintf);
		}
	}
	DrawCurrentMaterialWindow(*this);
}

void VulkanGLTFSampleViewer::loadSettingsFromIni()
{
	{
		std::string maxDistanceValue;
		if (ImGuiIOHelper::readValueApp("GLTFSampleViewer", "ShadowMaxDistance", maxDistanceValue)) {
			try {
				shadowPass_.maxDistance = std::max(1.0f, std::stof(maxDistanceValue));
			}
			catch (...) {
			}
		}
		ImGuiIOHelper::readBoolApp("GLTFSampleViewer", "ShadowMaxDistanceAuto", shadowMaxDistanceAuto_);
		shadowMaxDistanceAutoValue_ = shadowPass_.maxDistance;
	}
	{
		ImGuiIOHelper::readValueApp("GLTFSampleViewer", "IblBakePanoramaPath", envIblPanoramaPath_);
		if (envIblPanoramaPath_.empty()) {
			ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastPanoramaFile", envIblPanoramaPath_);
		}

		int iblBakeResolution = static_cast<int>(envIblBakeConfig_.cubemapResolution);
		if (ImGuiIOHelper::readIntApp("GLTFSampleViewer", "IblBakeResolution", iblBakeResolution)) {
			envIblBakeConfig_.cubemapResolution = static_cast<uint32_t>(std::clamp(iblBakeResolution, 16, 4096));
		}

		int iblBakeSamples = static_cast<int>(envIblBakeConfig_.sampleCount);
		if (ImGuiIOHelper::readIntApp("GLTFSampleViewer", "IblBakeSampleCount", iblBakeSamples)) {
			envIblBakeConfig_.sampleCount = static_cast<uint32_t>(std::clamp(iblBakeSamples, 1, 65536));
		}

		int iblBakeMipCount = static_cast<int>(envIblBakeConfig_.mipmapCount);
		if (ImGuiIOHelper::readIntApp("GLTFSampleViewer", "IblBakeMipCount", iblBakeMipCount)) {
			envIblBakeConfig_.mipmapCount = static_cast<uint32_t>(std::max(0, iblBakeMipCount));
		}

		int iblBakeFormat = static_cast<int>(envIblBakeConfig_.outputFormat);
		if (ImGuiIOHelper::readIntApp("GLTFSampleViewer", "IblBakeOutputFormat", iblBakeFormat)) {
			envIblBakeConfig_.outputFormat = static_cast<uint32_t>(std::max(0, iblBakeFormat));
		}

		std::string iblBakeLodBias;
		if (ImGuiIOHelper::readValueApp("GLTFSampleViewer", "IblBakeLodBias", iblBakeLodBias)) {
			try {
				envIblBakeConfig_.lodBias = std::stof(iblBakeLodBias);
			}
			catch (...) {
			}
		}
	}

	const std::string section = "Validation";
	ImGuiIOHelper::readBoolApp(section, "Enable", settings.validation);
	ImGuiIOHelper::readBoolApp(section, "GpuAssisted", settings.validationGpuAssisted);
	ImGuiIOHelper::readBoolApp(section, "GpuAssistedReserveBinding", settings.validationGpuAssistedReserveBinding);
	ImGuiIOHelper::readBoolApp(section, "Sync", settings.validationSync);
	ImGuiIOHelper::readBoolApp(section, "BestPractices", settings.validationBestPractices);
	ImGuiIOHelper::readBoolApp(section, "DebugPrintf", settings.validationDebugPrintf);
}


void VulkanGLTFSampleViewer::applyStartupArgsFromCommandLine()
{
	auto parseBool = [](const std::string& value, bool& outValue) -> bool {
		std::string lower = value;
		std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
		if (lower == "1" || lower == "true" || lower == "on") {
			outValue = true;
			return true;
		}
		if (lower == "0" || lower == "false" || lower == "off") {
			outValue = false;
			return true;
		}
		return false;
	};

	for (size_t i = 1; i < args.size(); ++i) {
		const std::string arg = args[i] ? std::string(args[i]) : std::string();
		if (arg.empty()) continue;

		if (arg.rfind("--gltf-model=", 0) == 0) {
			modelFilleName_ = arg.substr(std::string("--gltf-model=").size());
			if (!modelFilleName_.empty()) {
				const std::string ext = vks::tools::getFileNameExtension(modelFilleName_);
				if (!ext.empty()) modelGlb_ = (ext == "glb");
			}
			continue;
		}
		if (arg.rfind("--gltf-model-glb=", 0) == 0) {
			bool value = modelGlb_;
			if (parseBool(arg.substr(std::string("--gltf-model-glb=").size()), value)) modelGlb_ = value;
			continue;
		}
		if (arg.rfind("--gltf-gdr=", 0) == 0) {
			bool value = gpuDrivenEnabled_;
			if (parseBool(arg.substr(std::string("--gltf-gdr=").size()), value)) gpuDrivenEnabled_ = value;
			continue;
		}
		if (arg.rfind("--gltf-smaa=", 0) == 0) {
			bool value = smaaEnabled_;
			if (parseBool(arg.substr(std::string("--gltf-smaa=").size()), value)) smaaEnabled_ = value;
			continue;
		}
		if (arg.rfind("--gltf-wireframe=", 0) == 0) {
			bool value = wireframe_;
			if (parseBool(arg.substr(std::string("--gltf-wireframe=").size()), value)) wireframe_ = value;
			continue;
		}
	}
}
