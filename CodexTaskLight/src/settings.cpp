#include "settings.h"

#include <shlobj.h>

#include <algorithm>
#include <array>
#include <cwchar>
#include <string>

namespace {

constexpr wchar_t kGeneralSection[] = L"General";
constexpr std::array<const wchar_t*, 4> kStateSections{
    L"Running", L"NeedsInput", L"Completed", L"Failed"
};

bool IsFile(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring JoinPath(const std::wstring& directory, const wchar_t* name) {
    if (directory.empty()) return name ? std::wstring(name) : std::wstring{};
    if (directory.back() == L'\\' || directory.back() == L'/') {
        return directory + (name ? name : L"");
    }
    return directory + L"\\" + (name ? name : L"");
}

std::wstring GetExecutableDirectory() {
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(),
                                            static_cast<DWORD>(executable.size()));
    if (length == 0 || length >= executable.size()) return {};
    executable.resize(length);
    const std::size_t slash = executable.find_last_of(L"\\/");
    if (slash == std::wstring::npos) return {};
    return executable.substr(0, slash);
}

bool CanWriteDirectory(const std::wstring& directory) {
    if (directory.empty()) return false;
    wchar_t fileName[96]{};
    swprintf_s(fileName, L".codex-task-light-%lu-%llu.tmp",
               GetCurrentProcessId(), static_cast<unsigned long long>(GetTickCount64()));
    const std::wstring probe = JoinPath(directory, fileName);
    HANDLE file = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    CloseHandle(file);
    return true;
}

std::wstring GetLocalSettingsPath() {
    PWSTR localAppData = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE,
                                    nullptr, &localAppData))) {
        return {};
    }
    std::wstring directory(localAppData);
    CoTaskMemFree(localAppData);
    directory = JoinPath(directory, L"CodexTaskLight");
    const int result = SHCreateDirectoryExW(nullptr, directory.c_str(), nullptr);
    if (result != ERROR_SUCCESS && result != ERROR_ALREADY_EXISTS &&
        result != ERROR_FILE_EXISTS) {
        return {};
    }
    return JoinPath(directory, L"CodexTaskLight.ini");
}

int ReadInt(const std::wstring& path, const wchar_t* section, const wchar_t* key, int fallback) {
    return static_cast<int>(GetPrivateProfileIntW(section, key, fallback, path.c_str()));
}

std::wstring ReadString(const std::wstring& path, const wchar_t* section,
                        const wchar_t* key, const wchar_t* fallback) {
    std::array<wchar_t, 128> buffer{};
    GetPrivateProfileStringW(section, key, fallback, buffer.data(),
                             static_cast<DWORD>(buffer.size()), path.c_str());
    return buffer.data();
}

bool ParseColor(const std::wstring& value, COLORREF& color) {
    const wchar_t* cursor = value.c_str();
    if (*cursor == L'#') ++cursor;
    if (wcslen(cursor) != 6) return false;

    wchar_t* end = nullptr;
    const unsigned long rgb = wcstoul(cursor, &end, 16);
    if (!end || *end != L'\0' || rgb > 0xFFFFFFUL) return false;
    color = RGB((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
    return true;
}

std::wstring ColorText(COLORREF color) {
    wchar_t text[16]{};
    swprintf_s(text, L"#%02X%02X%02X", GetRValue(color), GetGValue(color), GetBValue(color));
    return text;
}

bool WriteValue(const std::wstring& path, const wchar_t* section,
                const wchar_t* key, const std::wstring& value) {
    return WritePrivateProfileStringW(section, key, value.c_str(), path.c_str()) != FALSE;
}

bool WriteInt(const std::wstring& path, const wchar_t* section,
              const wchar_t* key, int value) {
    return WriteValue(path, section, key, std::to_wstring(value));
}

template <typename Enum>
Enum NormalizeEnum(Enum value, int minimum, int maximum, Enum fallback) {
    const int numeric = static_cast<int>(value);
    return numeric >= minimum && numeric <= maximum ? value : fallback;
}

} // namespace

AppSettings DefaultSettings() {
    AppSettings settings{};
    settings.states[static_cast<std::size_t>(LightStyleSlot::Running)] = {
        RGB(25, 132, 255), LightEffect::Breathe, 3200
    };
    settings.states[static_cast<std::size_t>(LightStyleSlot::NeedsInput)] = {
        RGB(255, 153, 24), LightEffect::Breathe, 1050
    };
    settings.states[static_cast<std::size_t>(LightStyleSlot::Completed)] = {
        RGB(45, 210, 105), LightEffect::Steady, 1200
    };
    settings.states[static_cast<std::size_t>(LightStyleSlot::Failed)] = {
        RGB(255, 48, 67), LightEffect::Blink, 640
    };
    return settings;
}

void NormalizeSettings(AppSettings& settings) {
    settings.position = NormalizeEnum(settings.position, 0, 3, BarPosition::Top);
    settings.shape = NormalizeEnum(settings.shape, 0, 2, BarShape::Rectangle);
    settings.monitorMode = NormalizeEnum(settings.monitorMode, 0, 1, MonitorMode::All);
    settings.taskCount = std::clamp(settings.taskCount, kMinimumTaskCount, kMaximumTaskCount);
    settings.thickness = std::clamp(settings.thickness, 2, 160);
    settings.lengthPercent = std::clamp(settings.lengthPercent, 5, 100);
    settings.edgeOffset = std::clamp(settings.edgeOffset, 0, 1000);
    settings.axisOffset = std::clamp(settings.axisOffset, -4000, 4000);
    settings.cornerRadius = std::clamp(settings.cornerRadius, 0, 80);
    settings.brightnessPercent = std::clamp(settings.brightnessPercent, 10, 100);
    settings.completedDimDelaySeconds = std::clamp(settings.completedDimDelaySeconds, 0, 86400);
    for (StateStyle& style : settings.states) {
        style.effect = NormalizeEnum(style.effect, 0, 2, LightEffect::Steady);
        style.periodMs = std::clamp(style.periodMs, 100, 10000);
    }
}

std::wstring GetSettingsPath() {
    static const std::wstring resolved = [] {
        const std::wstring executableDirectory = GetExecutableDirectory();
        const std::wstring portable = JoinPath(executableDirectory, L"CodexTaskLight.ini");
        if (IsFile(portable) || CanWriteDirectory(executableDirectory)) return portable;
        const std::wstring local = GetLocalSettingsPath();
        return local.empty() ? portable : local;
    }();
    return resolved;
}

bool LoadSettings(AppSettings& settings) {
    settings = DefaultSettings();
    const std::wstring path = GetSettingsPath();
    if (path.empty() || !IsFile(path)) return false;

    settings.position = static_cast<BarPosition>(ReadInt(
        path, kGeneralSection, L"Position", static_cast<int>(settings.position)));
    settings.shape = static_cast<BarShape>(ReadInt(
        path, kGeneralSection, L"Shape", static_cast<int>(settings.shape)));
    settings.monitorMode = static_cast<MonitorMode>(ReadInt(
        path, kGeneralSection, L"MonitorMode", static_cast<int>(settings.monitorMode)));
    settings.taskCount = ReadInt(path, kGeneralSection, L"TaskCount", settings.taskCount);
    settings.thickness = ReadInt(path, kGeneralSection, L"Thickness", settings.thickness);
    settings.lengthPercent = ReadInt(path, kGeneralSection, L"LengthPercent", settings.lengthPercent);
    settings.edgeOffset = ReadInt(path, kGeneralSection, L"EdgeOffset", settings.edgeOffset);
    settings.axisOffset = ReadInt(path, kGeneralSection, L"AxisOffset", settings.axisOffset);
    settings.cornerRadius = ReadInt(path, kGeneralSection, L"CornerRadius", settings.cornerRadius);
    settings.brightnessPercent = ReadInt(
        path, kGeneralSection, L"BrightnessPercent", settings.brightnessPercent);
    settings.completedDimDelaySeconds = ReadInt(
        path, kGeneralSection, L"CompletedDimDelaySeconds", settings.completedDimDelaySeconds);
    settings.gradient = ReadInt(path, kGeneralSection, L"Gradient", settings.gradient ? 1 : 0) != 0;

    for (std::size_t index = 0; index < settings.states.size(); ++index) {
        StateStyle& style = settings.states[index];
        COLORREF parsed = style.color;
        if (ParseColor(ReadString(path, kStateSections[index], L"Color",
                                  ColorText(style.color).c_str()), parsed)) {
            style.color = parsed;
        }
        style.effect = static_cast<LightEffect>(ReadInt(
            path, kStateSections[index], L"Effect", static_cast<int>(style.effect)));
        style.periodMs = ReadInt(path, kStateSections[index], L"PeriodMs", style.periodMs);
    }
    NormalizeSettings(settings);
    return true;
}

bool SaveSettings(const AppSettings& input) {
    AppSettings settings = input;
    NormalizeSettings(settings);
    const std::wstring path = GetSettingsPath();
    if (path.empty()) return false;

    bool ok = true;
    ok = WriteInt(path, kGeneralSection, L"Version", 5) && ok;
    ok = WriteInt(path, kGeneralSection, L"Position", static_cast<int>(settings.position)) && ok;
    ok = WriteInt(path, kGeneralSection, L"Shape", static_cast<int>(settings.shape)) && ok;
    ok = WriteInt(path, kGeneralSection, L"MonitorMode", static_cast<int>(settings.monitorMode)) && ok;
    ok = WriteInt(path, kGeneralSection, L"TaskCount", settings.taskCount) && ok;
    ok = WriteInt(path, kGeneralSection, L"Thickness", settings.thickness) && ok;
    ok = WriteInt(path, kGeneralSection, L"LengthPercent", settings.lengthPercent) && ok;
    ok = WriteInt(path, kGeneralSection, L"EdgeOffset", settings.edgeOffset) && ok;
    ok = WriteInt(path, kGeneralSection, L"AxisOffset", settings.axisOffset) && ok;
    ok = WriteInt(path, kGeneralSection, L"CornerRadius", settings.cornerRadius) && ok;
    ok = WriteInt(path, kGeneralSection, L"BrightnessPercent", settings.brightnessPercent) && ok;
    ok = WriteInt(path, kGeneralSection, L"CompletedDimDelaySeconds",
                  settings.completedDimDelaySeconds) && ok;
    ok = WriteInt(path, kGeneralSection, L"Gradient", settings.gradient ? 1 : 0) && ok;

    for (std::size_t index = 0; index < settings.states.size(); ++index) {
        const StateStyle& style = settings.states[index];
        ok = WriteValue(path, kStateSections[index], L"Color", ColorText(style.color)) && ok;
        ok = WriteInt(path, kStateSections[index], L"Effect", static_cast<int>(style.effect)) && ok;
        ok = WriteInt(path, kStateSections[index], L"PeriodMs", style.periodMs) && ok;
    }
    WritePrivateProfileStringW(nullptr, nullptr, nullptr, path.c_str());
    return ok;
}

StateStyle& StyleAt(AppSettings& settings, LightStyleSlot slot) {
    return settings.states[static_cast<std::size_t>(slot)];
}

const StateStyle& StyleAt(const AppSettings& settings, LightStyleSlot slot) {
    return settings.states[static_cast<std::size_t>(slot)];
}
