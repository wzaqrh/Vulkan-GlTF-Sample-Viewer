#include "VulkanGLTFSampleViewer.h"
#include "ImGuiIOHelper.h"
#include "IniFileHelper.h"
#include <algorithm>
#include <cctype>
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

static bool saveCameraStateToIni(const std::string& iniPath, const Camera1::CameraState& state)
{
	const std::string section = "Camera";
	bool ok = true;
	ok = ok && IniFileHelper::writeValue(iniPath, section, "format_version", "1");
	ok = ok && writeIniFloat(iniPath, section, "position_x", state.position.x);
	ok = ok && writeIniFloat(iniPath, section, "position_y", state.position.y);
	ok = ok && writeIniFloat(iniPath, section, "position_z", state.position.z);
	ok = ok && writeIniFloat(iniPath, section, "direction_x", state.direction.x);
	ok = ok && writeIniFloat(iniPath, section, "direction_y", state.direction.y);
	ok = ok && writeIniFloat(iniPath, section, "direction_z", state.direction.z);
	ok = ok && writeIniFloat(iniPath, section, "up_x", state.up.x);
	ok = ok && writeIniFloat(iniPath, section, "up_y", state.up.y);
	ok = ok && writeIniFloat(iniPath, section, "up_z", state.up.z);
	ok = ok && writeIniFloat(iniPath, section, "near", state.nearClip);
	ok = ok && writeIniFloat(iniPath, section, "far", state.farClip);
	ok = ok && writeIniFloat(iniPath, section, "fov", state.fov);
	ok = ok && writeIniFloat(iniPath, section, "aspect", state.aspect);
	ok = ok && writeIniFloat(iniPath, section, "distance", state.distance);
	ok = ok && writeIniFloat(iniPath, section, "base_distance", state.baseDistance);
	ok = ok && writeIniFloat(iniPath, section, "exposure", state.exposure);
	return ok;
}

static bool loadCameraStateFromIni(const std::string& iniPath, Camera1::CameraState& outState)
{
	const std::string section = "Camera";
	bool ok = true;
	ok = ok && readIniFloat(iniPath, section, "position_x", outState.position.x);
	ok = ok && readIniFloat(iniPath, section, "position_y", outState.position.y);
	ok = ok && readIniFloat(iniPath, section, "position_z", outState.position.z);
	ok = ok && readIniFloat(iniPath, section, "direction_x", outState.direction.x);
	ok = ok && readIniFloat(iniPath, section, "direction_y", outState.direction.y);
	ok = ok && readIniFloat(iniPath, section, "direction_z", outState.direction.z);
	ok = ok && readIniFloat(iniPath, section, "up_x", outState.up.x);
	ok = ok && readIniFloat(iniPath, section, "up_y", outState.up.y);
	ok = ok && readIniFloat(iniPath, section, "up_z", outState.up.z);
	ok = ok && readIniFloat(iniPath, section, "near", outState.nearClip);
	ok = ok && readIniFloat(iniPath, section, "far", outState.farClip);
	ok = ok && readIniFloat(iniPath, section, "fov", outState.fov);
	ok = ok && readIniFloat(iniPath, section, "aspect", outState.aspect);
	ok = ok && readIniFloat(iniPath, section, "distance", outState.distance);
	ok = ok && readIniFloat(iniPath, section, "base_distance", outState.baseDistance);
	ok = ok && readIniFloat(iniPath, section, "exposure", outState.exposure);
	return ok;
}

static bool handleSaveCameraToIni(Camera1& camera, Camera1::CameraState& outSavedState, std::string& outStatus)
{
	Camera1::CameraState currentState{};
	if (!camera.saveCurrentState(currentState)) {
		outStatus = "Camera save failed.";
		return false;
	}

	std::string initPath;
	ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastCameraFile", initPath);
	if (initPath.empty()) initPath = "camera_state.ini";
	const std::string savePath = SaveCameraIniFileDialog(initPath);
	if (savePath.empty()) {
		outStatus = "Camera save canceled.";
		return false;
	}

	if (!saveCameraStateToIni(savePath, currentState)) {
		outStatus = "Camera INI write failed.";
		return false;
	}

	outSavedState = currentState;
	outStatus = "Camera saved to INI.";
	ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "LastCameraFile", savePath);
	return true;
}

static bool handleLoadCameraFromIni(Camera1& camera, Camera1::CameraState& outLoadedState, std::string& outStatus)
{
	std::string initPath;
	ImGuiIOHelper::readValueApp("GLTFSampleViewer", "LastCameraFile", initPath);
	if (initPath.empty()) initPath = "camera_state.ini";
	const std::string loadPath = OpenCameraIniFileDialog(initPath);
	if (loadPath.empty()) {
		outStatus = "Camera load canceled.";
		return false;
	}

	Camera1::CameraState loadedState{};
	if (!loadCameraStateFromIni(loadPath, loadedState)) {
		outStatus = "Camera INI parse failed.";
		return false;
	}
	if (!camera.loadCurrentState(loadedState)) {
		outStatus = "Camera load failed.";
		return false;
	}

	outLoadedState = loadedState;
	outStatus = "Camera loaded from INI.";
	ImGuiIOHelper::writeValueApp("GLTFSampleViewer", "LastCameraFile", loadPath);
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
static std::vector<std::string> sEnviromentAssets = 
{
	"neutral", 
	"pisa", 
	"footprint_court", 
	"doge2"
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
void VulkanGLTFSampleViewer::OnUpdateUIOverlay(vks::UIOverlay* overlay)
{
	cameraFixed_ = ui.visible && ImGui::GetIO().WantCaptureMouse;
	int enviromentIndex, enviromentIndexOld;
	enviromentIndex = enviromentIndexOld = getIndex(sEnviromentAssets, enviromentName_);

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
	const float oldShadowZDeadZoneRatio = shadowZDeadZoneRatio_;
	const float oldShadowZNearTightenRatio = shadowZNearTightenRatio_;
	const float oldShadowZFarTightenRatio = shadowZFarTightenRatio_;
	const float oldShadowZNearTightenMinStep = shadowZNearTightenMinStep_;
	const float oldShadowZFarTightenMinStep = shadowZFarTightenMinStep_;
	const bool oldSmaaEnabled = smaaEnabled_;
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
		ImGui_Combo("Environment", vector2map(sEnviromentAssets), enviromentIndex);
		overlay->checkBox("Show EnviromentMap", &showEnviromentMap_);
		overlay->checkBox("Blur Enviroment", &enviroment_->environmentBlur);
		ImGui_Combo("EnviromentMap Rotation", sDegreeMappings, enviroment_->environmentRotation);

		overlay->checkBox("Enable IBL", &constantValue_.useIbl());
		ImGui::SliderFloat("IBL Intensity", &enviroment_->envIntensity, 0.01f, 100.0f, "%.2f", 10);
		overlay->checkBox("Enable Punctual", &constantValue_.usePunctual());

		ImGui_Combo("Cameras", vector2map(userCamera_->getCameraNames()), cameraIndex);
		if (ImGui::Button("Save Camera...")) {
			if (handleSaveCameraToIni(*userCamera_, savedCameraState_, cameraStateStatus_)) savedCameraStateValid_ = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Load Camera...")) {
			if (handleLoadCameraFromIni(*userCamera_, savedCameraState_, cameraStateStatus_)) {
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
		ImGui::SliderFloat("Shadow Max Distance", &shadowPass_.maxDistance, 1.0f, 1000.0f, "%.1f", 10);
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
		destroyRenderGraph();
		preparePipelines();
	}
	if (oldSmaaEnabled != smaaEnabled_) {
		destroyRenderGraph();
		if (smaaEnabled_) createSmaaPassResources();
		else smaaPass_.destroy(device, descriptorPool);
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
		oldShadowMaxDistance != shadowPass_.maxDistance ||
		oldShadowZDeadZoneRatio != shadowZDeadZoneRatio_ ||
		oldShadowZNearTightenRatio != shadowZNearTightenRatio_ ||
		oldShadowZFarTightenRatio != shadowZFarTightenRatio_ ||
		oldShadowZNearTightenMinStep != shadowZNearTightenMinStep_ ||
		oldShadowZFarTightenMinStep != shadowZFarTightenMinStep_) {
		for (auto& valid : shadowPass_.zHysteresisValidByCascade) valid = false;
	}
	if (enviromentIndex != enviromentIndexOld)
	{
		enviromentName_ = sEnviromentAssets[enviromentIndex];
		reloadEnviroment();
	}
	if (modelIndex != modelIndexOld || isGlb != modelGlb_ || floorScaleXZ_ != floorScaleXZOld || floorYOffset_ != floorYOffsetOld)
	{
		if (modelIndex != modelIndexOld || isGlb != modelGlb_) {
			modelFilleName_ = sModelAssets[modelIndex];
			modelGlb_ = isGlb;
		}
		reloadModel();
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
}

void VulkanGLTFSampleViewer::loadSettingsFromIni()
{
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
