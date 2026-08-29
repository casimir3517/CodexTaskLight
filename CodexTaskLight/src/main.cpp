#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "settings.h"
#include "../resource.h"

#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <sddl.h>
#include <uxtheme.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwctype>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

constexpr wchar_t kAppName[] = L"Codex Task Light";
constexpr wchar_t kAppVersion[] = L"1.4.0";
constexpr wchar_t kControllerClass[] = L"CodexTaskLight.Controller.v1";
constexpr wchar_t kOverlayClass[] = L"CodexTaskLight.Overlay.v1";
constexpr wchar_t kSettingsClass[] = L"CodexTaskLight.Settings.v2";
constexpr wchar_t kPaletteClass[] = L"CodexTaskLight.Palette.v1";
constexpr wchar_t kMutexName[] = L"Local\\CodexTaskLight.Singleton.v1";
constexpr wchar_t kSignalPipeName[] = L"\\\\.\\pipe\\CodexTaskLight.Signal.v6";
constexpr wchar_t kHookMarker[] = L"--codex-task-light-hook";
constexpr char kManagedMarker[] = "Codex Task Light managed hooks v1";
constexpr std::uint32_t kSignalPacketVersion = 5;
constexpr std::size_t kMaxSessionSlotCount = static_cast<std::size_t>(kMaximumTaskCount);
constexpr std::size_t kConversationPreviewLength = 14;
constexpr std::size_t kNoSessionSlot = static_cast<std::size_t>(-1);
constexpr UINT kTrayMessage = WM_APP + 1;
constexpr UINT kShowSettingsMessage = WM_APP + 2;
constexpr UINT kExitMessage = WM_APP + 3;
constexpr UINT kGeometryChangedMessage = WM_APP + 4;
constexpr UINT kPipeSignalMessage = WM_APP + 5;
constexpr UINT kWatcherStateMessage = WM_APP + 6;
constexpr UINT kAnimationTimer = 1;
constexpr ULONG_PTR kPacketTag = 0x43544C31; // CTL1

enum class SignalKind : std::uint32_t {
    Ignore = 0,
    Idle = 1,
    Running = 2,
    NeedsInput = 3,
    Completed = 4,
    Failed = 5,
    SessionEnd = 6,
};

enum class SignalSource : std::uint32_t {
    Manual = 0,
    CodexHook = 1,
    CodexSessionLog = 2,
};

enum class ConnectionState {
    Missing,
    Connected,
    NeedsRepair,
    Conflict,
};

struct SignalPacket {
    std::uint32_t version = kSignalPacketVersion;
    SignalKind kind = SignalKind::Ignore;
    SignalSource source = SignalSource::Manual;
    std::uint32_t reserved = 0;
    wchar_t session[160]{};
    wchar_t turn[160]{};
    wchar_t project[96]{};
    wchar_t conversation[96]{};
};

struct SessionSlot {
    bool occupied = false;
    SignalKind state = SignalKind::Running;
    std::wstring session;
    std::wstring turn;
    std::wstring project;
    std::wstring conversation;
    ULONGLONG updatedAt = 0;
};

HINSTANCE g_instance = nullptr;
HWND g_controller = nullptr;
std::vector<HWND> g_overlays;
std::array<SessionSlot, kMaxSessionSlotCount> g_sessionSlots{};
SignalKind g_displayState = SignalKind::Idle;
NOTIFYICONDATAW g_tray{};
UINT g_taskbarCreated = 0;
AppSettings g_settings = DefaultSettings();
AppSettings g_settingsBeforeDialog = DefaultSettings();
AppSettings g_settingsDraft = DefaultSettings();
HWND g_settingsWindow = nullptr;
HWND g_paletteWindow = nullptr;
HANDLE g_pipeStopEvent = nullptr;
HANDLE g_pipeReadyEvent = nullptr;
HANDLE g_pipeThread = nullptr;
HANDLE g_sessionWatcherStopEvent = nullptr;
HANDLE g_sessionWatcherReadyEvent = nullptr;
HANDLE g_sessionWatcherThread = nullptr;
HFONT g_uiFont = nullptr;
HFONT g_titleFont = nullptr;
HFONT g_sectionFont = nullptr;
HFONT g_captionFont = nullptr;
HBRUSH g_cardBrush = nullptr;
HBRUSH g_heroBrush = nullptr;
HBRUSH g_footerBrush = nullptr;
bool g_keepSettingsOnClose = false;
bool g_previewActive = false;
bool g_directEditMode = false;
bool g_glassEnabled = false;
bool g_signalBridgeOnline = false;
std::atomic_bool g_sessionWatcherOnline = false;
bool g_codexVerifiedThisRun = false;
SignalSource g_lastSignalSource = SignalSource::Manual;
SignalKind g_lastLiveState = SignalKind::Idle;
std::uint64_t g_realEventCount = 0;
SignalKind g_previewState = SignalKind::Running;
ConnectionState g_connectionSnapshot = ConnectionState::Missing;
std::array<HWND, 4> g_colorButtons{};
std::array<HWND, 4> g_effectCombos{};
std::array<HWND, 4> g_periodEdits{};
std::array<COLORREF, 16> g_customColors{};
std::size_t g_paletteStateIndex = 0;

enum class OverlayDragMode {
    None,
    Move,
    Left,
    Right,
    Top,
    Bottom,
    TopLeft,
    TopRight,
    BottomLeft,
    BottomRight,
};

struct OverlayDragState {
    HWND window = nullptr;
    OverlayDragMode mode = OverlayDragMode::None;
    POINT startCursor{};
    RECT startRect{};
    RECT monitorRect{};
};

OverlayDragState g_overlayDrag{};

constexpr std::array<COLORREF, 24> kPaletteColors{{
    RGB(10, 132, 255), RGB(90, 200, 250), RGB(50, 215, 75), RGB(48, 209, 88),
    RGB(255, 214, 10), RGB(255, 159, 10), RGB(255, 69, 58), RGB(255, 55, 95),
    RGB(191, 90, 242), RGB(175, 82, 222), RGB(94, 92, 230), RGB(100, 210, 255),
    RGB(64, 156, 255), RGB(52, 199, 89), RGB(255, 204, 0), RGB(255, 149, 0),
    RGB(255, 59, 48), RGB(255, 45, 85), RGB(88, 86, 214), RGB(172, 142, 104),
    RGB(142, 142, 147), RGB(99, 99, 102), RGB(44, 44, 46), RGB(245, 245, 247),
}};

enum MenuCommand : UINT {
    MenuAcknowledge = 1001,
    MenuSettings,
    MenuTestRunning,
    MenuTestNeedsInput,
    MenuTestCompleted,
    MenuTestFailed,
    MenuInstallHooks,
    MenuUninstallHooks,
    MenuExit,
};

enum SettingsControl : UINT {
    ControlPosition = 2001,
    ControlMonitor,
    ControlShape,
    ControlTaskCount,
    ControlThickness,
    ControlLength,
    ControlOffset,
    ControlRadius,
    ControlBrightness,
    ControlDuration,
    ControlAxisOffset,
    ControlGradient,
    ControlPreviewState,
    ControlPreview,
    ControlStopPreview,
    ControlDefaults,
    ControlSave,
    ControlCancel,
    ControlConnectionStatus,
    ControlConnectionDetail,
    ControlConnectionAction,
    ControlDirectEdit,
    ControlEditHint,
    ControlAppTitle,
    ControlAppSubtitle,
    ControlAppearanceHeading,
    ControlStylesHeading,
    ControlPreviewHeading,
    ControlConfigPath,
    ControlColorBase = 2100,
    ControlEffectBase = 2200,
    ControlPeriodBase = 2300,
};

enum PaletteControl : UINT {
    PaletteColorBase = 3000,
    PaletteMoreColors = 3100,
};

std::wstring Utf8ToWide(const std::string& value) {
    if (value.empty()) {
        return {};
    }
    const int required = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                                              static_cast<int>(value.size()), nullptr, 0);
    if (required <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(required), L'\0');
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, value.data(),
                        static_cast<int>(value.size()), result.data(), required);
    return result;
}

std::string WideToUtf8(const std::wstring& value) {
    if (value.empty()) {
        return {};
    }
    const int required = WideCharToMultiByte(CP_UTF8, 0, value.data(),
                                              static_cast<int>(value.size()), nullptr, 0,
                                              nullptr, nullptr);
    if (required <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(required), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()),
                        result.data(), required, nullptr, nullptr);
    return result;
}

void AppendUtf8Codepoint(std::string& output, std::uint32_t codepoint) {
    if (codepoint <= 0x7F) {
        output.push_back(static_cast<char>(codepoint));
    } else if (codepoint <= 0x7FF) {
        output.push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else if (codepoint <= 0xFFFF) {
        output.push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    } else {
        output.push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
        output.push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
    }
}

int HexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return 10 + c - 'a';
    if (c >= 'A' && c <= 'F') return 10 + c - 'A';
    return -1;
}

bool ParseHex4(const std::string& input, std::size_t offset, std::uint32_t& value) {
    if (offset + 4 > input.size()) return false;
    value = 0;
    for (std::size_t i = 0; i < 4; ++i) {
        const int digit = HexValue(input[offset + i]);
        if (digit < 0) return false;
        value = (value << 4) | static_cast<std::uint32_t>(digit);
    }
    return true;
}

std::string ExtractJsonString(const std::string& json, const std::string& key) {
    const std::string needle = "\"" + key + "\"";
    std::size_t cursor = 0;
    while ((cursor = json.find(needle, cursor)) != std::string::npos) {
        std::size_t pos = cursor + needle.size();
        while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
        if (pos >= json.size() || json[pos] != ':') {
            cursor += needle.size();
            continue;
        }
        ++pos;
        while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
        if (json.compare(pos, 4, "null") == 0) return {};
        if (pos >= json.size() || json[pos] != '"') return {};
        ++pos;

        std::string output;
        while (pos < json.size()) {
            const char c = json[pos++];
            if (c == '"') return output;
            if (c != '\\') {
                output.push_back(c);
                continue;
            }
            if (pos >= json.size()) return {};
            const char escape = json[pos++];
            switch (escape) {
                case '"': output.push_back('"'); break;
                case '\\': output.push_back('\\'); break;
                case '/': output.push_back('/'); break;
                case 'b': output.push_back('\b'); break;
                case 'f': output.push_back('\f'); break;
                case 'n': output.push_back('\n'); break;
                case 'r': output.push_back('\r'); break;
                case 't': output.push_back('\t'); break;
                case 'u': {
                    std::uint32_t first = 0;
                    if (!ParseHex4(json, pos, first)) return {};
                    pos += 4;
                    std::uint32_t codepoint = first;
                    if (first >= 0xD800 && first <= 0xDBFF && pos + 6 <= json.size() &&
                        json[pos] == '\\' && json[pos + 1] == 'u') {
                        std::uint32_t second = 0;
                        if (ParseHex4(json, pos + 2, second) && second >= 0xDC00 && second <= 0xDFFF) {
                            codepoint = 0x10000 + ((first - 0xD800) << 10) + (second - 0xDC00);
                            pos += 6;
                        }
                    }
                    AppendUtf8Codepoint(output, codepoint);
                    break;
                }
                default: return {};
            }
        }
        return {};
    }
    return {};
}

std::string ReadStdInUtf8() {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    if (input == nullptr || input == INVALID_HANDLE_VALUE) return {};
    std::string result;
    std::array<char, 4096> buffer{};
    DWORD bytesRead = 0;
    while (ReadFile(input, buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead, nullptr) &&
           bytesRead > 0) {
        result.append(buffer.data(), bytesRead);
        if (result.size() > 4 * 1024 * 1024) break;
    }
    return result;
}

void WriteStdOut(std::string_view text) {
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (output == nullptr || output == INVALID_HANDLE_VALUE || text.empty()) return;
    DWORD written = 0;
    WriteFile(output, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
}

std::wstring GetExecutablePath() {
    std::wstring path(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) return {};
    path.resize(length);
    return path;
}

bool EnsureAutoStartRegistration() {
    const std::wstring executable = GetExecutablePath();
    if (executable.empty()) return false;

    HKEY key = nullptr;
    const LONG opened = RegCreateKeyExW(
        HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0,
        nullptr, REG_OPTION_NON_VOLATILE, KEY_QUERY_VALUE | KEY_SET_VALUE,
        nullptr, &key, nullptr);
    if (opened != ERROR_SUCCESS) return false;

    const std::wstring command = L"\"" + executable + L"\" --background";
    std::vector<wchar_t> existing(32768, L'\0');
    DWORD type = 0;
    DWORD bytes = static_cast<DWORD>(existing.size() * sizeof(wchar_t));
    const LONG queried = RegQueryValueExW(
        key, L"CodexTaskLight", nullptr, &type,
        reinterpret_cast<BYTE*>(existing.data()), &bytes);
    bool ok = queried == ERROR_SUCCESS && type == REG_SZ &&
              _wcsicmp(existing.data(), command.c_str()) == 0;
    if (!ok) {
        ok = RegSetValueExW(
            key, L"CodexTaskLight", 0, REG_SZ,
            reinterpret_cast<const BYTE*>(command.c_str()),
            static_cast<DWORD>((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
    }
    RegCloseKey(key);
    return ok;
}

std::wstring GetEnvironmentValue(const wchar_t* name) {
    const DWORD required = GetEnvironmentVariableW(name, nullptr, 0);
    if (required == 0) return {};
    std::wstring value(required, L'\0');
    const DWORD length = GetEnvironmentVariableW(name, value.data(), required);
    if (length == 0 || length >= required) return {};
    value.resize(length);
    return value;
}

void TrimTrailingSeparators(std::wstring& path) {
    while (path.size() > 3 && (path.back() == L'\\' || path.back() == L'/')) {
        path.pop_back();
    }
}

std::wstring GetCodexRoot() {
    std::wstring configured = GetEnvironmentValue(L"CODEX_HOME");
    if (!configured.empty()) {
        TrimTrailingSeparators(configured);
        return configured;
    }

    PWSTR profile = nullptr;
    std::wstring result;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile, KF_FLAG_DEFAULT, nullptr, &profile))) {
        result.assign(profile);
        CoTaskMemFree(profile);
        result += L"\\.codex";
    }
    TrimTrailingSeparators(result);
    return result;
}

std::wstring GetSessionsRoot() {
    const std::wstring root = GetCodexRoot();
    return root.empty() ? std::wstring{} : root + L"\\sessions";
}

std::wstring GetHooksPath() {
    const std::wstring root = GetCodexRoot();
    return root.empty() ? std::wstring{} : root + L"\\hooks.json";
}

bool FileExists(const std::wstring& path) {
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool ReadFileUtf8(const std::wstring& path, std::string& content) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 16 * 1024 * 1024) {
        CloseHandle(file);
        return false;
    }
    content.assign(static_cast<std::size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    const bool ok = content.empty() ||
        ReadFile(file, content.data(), static_cast<DWORD>(content.size()), &read, nullptr);
    CloseHandle(file);
    if (!ok) return false;
    content.resize(read);
    if (content.size() >= 3 && static_cast<unsigned char>(content[0]) == 0xEF &&
        static_cast<unsigned char>(content[1]) == 0xBB &&
        static_cast<unsigned char>(content[2]) == 0xBF) {
        content.erase(0, 3);
    }
    return true;
}

bool WriteFileUtf8Atomic(const std::wstring& path, const std::string& content) {
    const std::wstring temporary = path + L".codex-task-light.tmp";
    HANDLE file = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool wrote = content.empty() ||
        WriteFile(file, content.data(), static_cast<DWORD>(content.size()), &written, nullptr);
    const bool flushed = wrote && FlushFileBuffers(file);
    CloseHandle(file);
    if (!flushed || written != content.size()) {
        DeleteFileW(temporary.c_str());
        return false;
    }
    if (!MoveFileExW(temporary.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temporary.c_str());
        return false;
    }
    return true;
}

std::wstring GetRuntimeStatusPath() {
    std::wstring path = GetSettingsPath();
    const std::size_t separator = path.find_last_of(L"\\/");
    if (separator == std::wstring::npos) return L"CodexTaskLight.status.json";
    path.resize(separator + 1);
    path += L"CodexTaskLight.status.json";
    return path;
}

std::string JsonEscape(const std::string& value) {
    std::string result;
    result.reserve(value.size() + 16);
    for (const unsigned char c : value) {
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\b': result += "\\b"; break;
            case '\f': result += "\\f"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default:
                if (c < 0x20) {
                    constexpr char hex[] = "0123456789ABCDEF";
                    result += "\\u00";
                    result.push_back(hex[c >> 4]);
                    result.push_back(hex[c & 0x0F]);
                } else {
                    result.push_back(static_cast<char>(c));
                }
        }
    }
    return result;
}

const char* SignalKindToken(SignalKind kind) {
    switch (kind) {
        case SignalKind::Idle: return "idle";
        case SignalKind::Running: return "running";
        case SignalKind::NeedsInput: return "needs-input";
        case SignalKind::Completed: return "completed";
        case SignalKind::Failed: return "failed";
        case SignalKind::SessionEnd: return "session-end";
        default: return "ignore";
    }
}

const char* SignalSourceToken(SignalSource source) {
    switch (source) {
        case SignalSource::CodexHook: return "codex-hook";
        case SignalSource::CodexSessionLog: return "codex-session-log";
        default: return "manual";
    }
}

void WriteRuntimeStatus() {
    const std::string json =
        std::string("{\n") +
        "  \"version\": 1,\n" +
        "  \"process_id\": " + std::to_string(GetCurrentProcessId()) + ",\n" +
        "  \"receiver_online\": " + (g_signalBridgeOnline ? "true" : "false") + ",\n" +
        "  \"session_watcher_online\": " +
            (g_sessionWatcherOnline.load() ? "true" : "false") + ",\n" +
        "  \"verified\": " + (g_codexVerifiedThisRun ? "true" : "false") + ",\n" +
        "  \"real_event_count\": " + std::to_string(g_realEventCount) + ",\n" +
        "  \"state\": \"" + SignalKindToken(g_lastLiveState) + "\",\n" +
        "  \"source\": \"" + SignalSourceToken(g_lastSignalSource) + "\",\n" +
        "  \"updated_tick_ms\": " + std::to_string(GetTickCount64()) + "\n" +
        "}\n";
    WriteFileUtf8Atomic(GetRuntimeStatusPath(), json);
}

bool ContainsAsciiCaseInsensitive(const std::string& text, const std::string& needle) {
    if (needle.empty()) return true;
    return std::search(text.begin(), text.end(), needle.begin(), needle.end(),
        [](unsigned char left, unsigned char right) {
            const auto fold = [](unsigned char value) {
                return value >= 'A' && value <= 'Z' ? static_cast<unsigned char>(value + ('a' - 'A'))
                                                   : value;
            };
            return fold(left) == fold(right);
        }) != text.end();
}

std::string BuildHooksJson(const std::wstring& executablePath) {
    const std::string command = "\"" + WideToUtf8(executablePath) + "\" " +
                                WideToUtf8(kHookMarker);
    const std::string escaped = JsonEscape(command);
    const auto handler = [&](int timeout) {
        return std::string("{\n          \"type\": \"command\",\n") +
               "          \"command\": \"" + escaped + "\",\n" +
               "          \"commandWindows\": \"" + escaped + "\",\n" +
               "          \"timeout\": " + std::to_string(timeout) + "\n" +
               "        }";
    };

    return std::string("{\n") +
        "  \"description\": \"" + kManagedMarker + "\",\n" +
        "  \"hooks\": {\n" +
        "    \"UserPromptSubmit\": [\n      {\n        \"hooks\": [\n        " + handler(3) +
        "\n        ]\n      }\n    ],\n" +
        "    \"PermissionRequest\": [\n      {\n        \"hooks\": [\n        " + handler(3) +
        "\n        ]\n      }\n    ],\n" +
        "    \"Stop\": [\n      {\n        \"hooks\": [\n        " + handler(3) +
        "\n        ]\n      }\n    ],\n" +
        "    \"SessionEnd\": [\n      {\n        \"hooks\": [\n        " + handler(3) +
        "\n        ]\n      }\n    ]\n" +
        "  }\n}\n";
}

ConnectionState GetConnectionState() {
    const std::wstring hooksPath = GetHooksPath();
    if (hooksPath.empty() || !FileExists(hooksPath)) return ConnectionState::Missing;
    std::string content;
    if (!ReadFileUtf8(hooksPath, content)) return ConnectionState::Conflict;
    if (content.find(kManagedMarker) == std::string::npos) return ConnectionState::Conflict;
    const std::string executable = WideToUtf8(GetExecutablePath());
    if (!executable.empty() && ContainsAsciiCaseInsensitive(content, JsonEscape(executable))) {
        return ConnectionState::Connected;
    }
    return ConnectionState::NeedsRepair;
}

bool InstallHooks(bool interactive) {
    const std::wstring root = GetCodexRoot();
    const std::wstring hooksPath = GetHooksPath();
    const std::wstring executable = GetExecutablePath();
    if (root.empty() || hooksPath.empty() || executable.empty()) return false;

    const ConnectionState state = GetConnectionState();
    if (state == ConnectionState::Conflict) {
        if (interactive) {
            MessageBoxW(g_controller,
                L"检测到你已经有自己的 ~/.codex/hooks.json。为避免覆盖现有配置，本版本没有自动修改它。\n\n"
                L"请先备份或合并现有 Hooks；后续版本会加入自动合并工具。",
                kAppName, MB_OK | MB_ICONWARNING);
        }
        return false;
    }

    const DWORD rootAttributes = GetFileAttributesW(root.c_str());
    if (rootAttributes != INVALID_FILE_ATTRIBUTES && !(rootAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }
    if (rootAttributes == INVALID_FILE_ATTRIBUTES) {
        const int createResult = SHCreateDirectoryExW(nullptr, root.c_str(), nullptr);
        if (createResult != ERROR_SUCCESS && createResult != ERROR_ALREADY_EXISTS &&
            createResult != ERROR_FILE_EXISTS) {
            return false;
        }
    }

    if (FileExists(hooksPath)) {
        const std::wstring backup = hooksPath + L".codex-task-light.bak";
        CopyFileW(hooksPath.c_str(), backup.c_str(), FALSE);
    }
    const bool ok = WriteFileUtf8Atomic(hooksPath, BuildHooksJson(executable));
    if (interactive) {
        MessageBoxW(g_controller,
            ok ? L"Codex 连接已登记。\n\n请在 Codex 侧边栏新建一个全新任务，或重启 Codex。\n"
                 L"继续或恢复安装 Hooks 之前创建的旧任务，不会加载新连接。"
               : L"无法写入 ~/.codex/hooks.json。请检查文件权限。",
            kAppName, MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONERROR));
    }
    return ok;
}

std::wstring TimestampSuffix() {
    SYSTEMTIME time{};
    GetLocalTime(&time);
    wchar_t buffer[48]{};
    swprintf_s(buffer, L".%04u%02u%02u-%02u%02u%02u.disabled",
               time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
    return buffer;
}

bool UninstallHooks(bool interactive) {
    const ConnectionState state = GetConnectionState();
    const std::wstring hooksPath = GetHooksPath();
    if (state == ConnectionState::Missing) return true;
    if (state == ConnectionState::Conflict || hooksPath.empty()) {
        if (interactive) {
            MessageBoxW(g_controller, L"当前 hooks.json 不是由 Codex Task Light 管理，未做任何修改。",
                        kAppName, MB_OK | MB_ICONWARNING);
        }
        return false;
    }
    const std::wstring recoveryPath = hooksPath + TimestampSuffix();
    const bool ok = MoveFileExW(hooksPath.c_str(), recoveryPath.c_str(), MOVEFILE_WRITE_THROUGH) != FALSE;
    if (interactive) {
        std::wstring message = ok
            ? L"Codex 连接已停用。原配置已保留为：\n" + recoveryPath
            : L"无法停用 Codex 连接，请检查文件权限。";
        MessageBoxW(g_controller, message.c_str(), kAppName,
                    MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONERROR));
    }
    return ok;
}

bool ContainsAny(const std::wstring& text, const std::vector<std::wstring_view>& patterns) {
    return std::any_of(patterns.begin(), patterns.end(), [&](std::wstring_view pattern) {
        return text.find(pattern) != std::wstring::npos;
    });
}

SignalKind ClassifyStoppedTurn(const std::wstring& message) {
    std::wstring lower = message;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](wchar_t c) {
        return static_cast<wchar_t>(std::towlower(c));
    });
    const std::vector<std::wstring_view> needsInput = {
        L"需要你提供", L"需要您提供", L"请提供", L"请确认", L"请选择", L"等待你的",
        L"need your input", L"need you to", L"please provide", L"please confirm",
        L"please choose", L"waiting for your", L"requires your approval"
    };
    if (ContainsAny(lower, needsInput)) return SignalKind::NeedsInput;

    const std::vector<std::wstring_view> failed = {
        L"无法完成", L"未能完成", L"任务失败", L"遇到阻塞", L"被阻止", L"发生系统错误",
        L"unable to complete", L"could not complete", L"couldn't complete", L"task failed",
        L"cannot continue", L"can't continue", L"blocked by", L"system error"
    };
    if (ContainsAny(lower, failed)) return SignalKind::Failed;
    return SignalKind::Completed;
}

std::wstring ProjectNameFromPath(std::wstring path) {
    while (path.size() > 1 && (path.back() == L'\\' || path.back() == L'/')) path.pop_back();
    const std::size_t separator = path.find_last_of(L"\\/");
    std::wstring name = separator == std::wstring::npos ? path : path.substr(separator + 1);
    if (name.empty() && path.size() >= 2 && path[1] == L':') name = path.substr(0, 2);
    return name;
}

std::wstring CurrentDirectoryProjectName() {
    const DWORD required = GetCurrentDirectoryW(0, nullptr);
    if (required == 0) return {};
    std::wstring path(required, L'\0');
    const DWORD length = GetCurrentDirectoryW(required, path.data());
    if (length == 0 || length >= required) return {};
    path.resize(length);
    return ProjectNameFromPath(std::move(path));
}

void TrimConversationWhitespace(std::wstring& text) {
    const auto isWhitespace = [](wchar_t value) { return std::iswspace(value) != 0; };
    const auto first = std::find_if_not(text.begin(), text.end(), isWhitespace);
    const auto last = std::find_if_not(text.rbegin(), text.rend(), isWhitespace).base();
    if (first >= last) {
        text.clear();
        return;
    }
    text.assign(first, last);
}

void RemoveLeadingContextBlocks(std::wstring& text) {
    constexpr std::array<std::pair<std::wstring_view, std::wstring_view>, 4> wrappers{{
        {L"<recommended_plugins>", L"</recommended_plugins>"},
        {L"<environment_context>", L"</environment_context>"},
        {L"<app_context>", L"</app_context>"},
        {L"<permissions instructions>", L"</permissions instructions>"},
    }};
    bool removed = true;
    while (removed) {
        removed = false;
        TrimConversationWhitespace(text);
        for (const auto& [opening, closing] : wrappers) {
            if (!text.starts_with(opening)) continue;
            const std::size_t end = text.find(closing, opening.size());
            if (end == std::wstring::npos) continue;
            text.erase(0, end + closing.size());
            removed = true;
            break;
        }
    }
}

std::wstring BuildConversationPreview(std::wstring text) {
    RemoveLeadingContextBlocks(text);
    std::wstring normalized;
    normalized.reserve(text.size());
    bool pendingSpace = false;
    for (wchar_t value : text) {
        if (std::iswspace(value)) {
            pendingSpace = !normalized.empty();
            continue;
        }
        if (pendingSpace) normalized.push_back(L' ');
        pendingSpace = false;
        normalized.push_back(value);
    }
    TrimConversationWhitespace(normalized);
    if (normalized.empty()) return {};

    std::wstring preview;
    std::size_t cursor = 0;
    std::size_t codepoints = 0;
    while (cursor < normalized.size() && codepoints < kConversationPreviewLength) {
        const wchar_t first = normalized[cursor++];
        preview.push_back(first);
        if (first >= 0xD800 && first <= 0xDBFF && cursor < normalized.size()) {
            const wchar_t second = normalized[cursor];
            if (second >= 0xDC00 && second <= 0xDFFF) {
                preview.push_back(second);
                ++cursor;
            }
        }
        ++codepoints;
    }
    if (cursor < normalized.size()) preview += L"…";
    return preview;
}

std::wstring ProjectNameFromHookJson(const std::string& json) {
    const std::string explicitName = ExtractJsonString(json, "project_name");
    if (!explicitName.empty()) return ProjectNameFromPath(Utf8ToWide(explicitName));

    constexpr std::array<const char*, 4> pathKeys{
        "cwd", "workspace_path", "workspace_root", "project_path"
    };
    for (const char* key : pathKeys) {
        const std::string path = ExtractJsonString(json, key);
        if (!path.empty()) return ProjectNameFromPath(Utf8ToWide(path));
    }
    return CurrentDirectoryProjectName();
}

SignalPacket PacketFromHookJson(const std::string& json) {
    SignalPacket packet{};
    packet.source = SignalSource::CodexHook;
    const std::string event = ExtractJsonString(json, "hook_event_name");
    if (event == "UserPromptSubmit") {
        packet.kind = SignalKind::Running;
    } else if (event == "PermissionRequest") {
        packet.kind = SignalKind::NeedsInput;
    } else if (event == "Stop") {
        packet.kind = ClassifyStoppedTurn(Utf8ToWide(ExtractJsonString(json, "last_assistant_message")));
    } else if (event == "SessionEnd") {
        packet.kind = SignalKind::SessionEnd;
    } else {
        packet.kind = SignalKind::Ignore;
    }

    const std::wstring session = Utf8ToWide(ExtractJsonString(json, "session_id"));
    const std::wstring turn = Utf8ToWide(ExtractJsonString(json, "turn_id"));
    const std::wstring project = ProjectNameFromHookJson(json);
    std::wstring conversation = Utf8ToWide(ExtractJsonString(json, "prompt"));
    if (conversation.empty()) {
        conversation = Utf8ToWide(ExtractJsonString(json, "user_prompt"));
    }
    conversation = BuildConversationPreview(std::move(conversation));
    wcsncpy_s(packet.session, session.c_str(), _TRUNCATE);
    wcsncpy_s(packet.turn, turn.c_str(), _TRUNCATE);
    wcsncpy_s(packet.project, project.c_str(), _TRUNCATE);
    wcsncpy_s(packet.conversation, conversation.c_str(), _TRUNCATE);
    return packet;
}

bool LaunchMainProcess() {
    const std::wstring executable = GetExecutablePath();
    if (executable.empty()) return false;
    std::wstring commandLine = L"\"" + executable + L"\" --background";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    const BOOL created = CreateProcessW(nullptr, commandLine.data(), nullptr, nullptr, FALSE,
                                        CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &startup, &process);
    if (!created) return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}

bool IsValidSignalPacket(const SignalPacket& packet) {
    const auto kind = static_cast<std::uint32_t>(packet.kind);
    const auto source = static_cast<std::uint32_t>(packet.source);
    return packet.version == kSignalPacketVersion &&
           kind >= static_cast<std::uint32_t>(SignalKind::Idle) &&
           kind <= static_cast<std::uint32_t>(SignalKind::SessionEnd) &&
           source <= static_cast<std::uint32_t>(SignalSource::CodexSessionLog);
}

bool SendSignalViaPipe(const SignalPacket& packet) {
    if (!WaitNamedPipeW(kSignalPipeName, 750) && GetLastError() != ERROR_SEM_TIMEOUT) {
        return false;
    }
    HANDLE pipe = CreateFileW(kSignalPipeName, GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (pipe == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(pipe, &packet, sizeof(packet), &written, nullptr) != FALSE &&
                    written == sizeof(packet);
    CloseHandle(pipe);
    return ok;
}

DWORD WINAPI SignalPipeThreadProc(void*) {
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"D:(A;;GA;;;WD)S:(ML;;NW;;;LW)",
            SDDL_REVISION_1, &descriptor, nullptr)) {
        return 1;
    }
    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.lpSecurityDescriptor = descriptor;

    while (WaitForSingleObject(g_pipeStopEvent, 0) == WAIT_TIMEOUT) {
        HANDLE pipe = CreateNamedPipeW(
            kSignalPipeName, PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
            1, 0, sizeof(SignalPacket), 0, &security);
        if (pipe == INVALID_HANDLE_VALUE) break;
        SetEvent(g_pipeReadyEvent);

        HANDLE connectEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!connectEvent) {
            CloseHandle(pipe);
            break;
        }
        OVERLAPPED connectOverlapped{};
        connectOverlapped.hEvent = connectEvent;
        bool connected = ConnectNamedPipe(pipe, &connectOverlapped) != FALSE;
        if (!connected) {
            const DWORD error = GetLastError();
            if (error == ERROR_PIPE_CONNECTED) {
                connected = true;
            } else if (error == ERROR_IO_PENDING) {
                HANDLE waits[] = {g_pipeStopEvent, connectEvent};
                connected = WaitForMultipleObjects(2, waits, FALSE, INFINITE) == WAIT_OBJECT_0 + 1;
            }
        }

        if (connected && WaitForSingleObject(g_pipeStopEvent, 0) == WAIT_TIMEOUT) {
            SignalPacket packet{};
            DWORD bytesRead = 0;
            HANDLE readEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
            if (readEvent) {
                OVERLAPPED readOverlapped{};
                readOverlapped.hEvent = readEvent;
                bool readOk = ReadFile(pipe, &packet, sizeof(packet), &bytesRead,
                                       &readOverlapped) != FALSE;
                if (!readOk && GetLastError() == ERROR_IO_PENDING) {
                    HANDLE waits[] = {g_pipeStopEvent, readEvent};
                    if (WaitForMultipleObjects(2, waits, FALSE, INFINITE) == WAIT_OBJECT_0 + 1) {
                        readOk = GetOverlappedResult(pipe, &readOverlapped, &bytesRead, FALSE) != FALSE;
                    }
                }
                if (readOk && bytesRead == sizeof(packet) && IsValidSignalPacket(packet)) {
                    packet.session[std::size(packet.session) - 1] = L'\0';
                    packet.turn[std::size(packet.turn) - 1] = L'\0';
                    packet.project[std::size(packet.project) - 1] = L'\0';
                    packet.conversation[std::size(packet.conversation) - 1] = L'\0';
                    DWORD_PTR ignored = 0;
                    SendMessageTimeoutW(g_controller, kPipeSignalMessage, 0,
                                        reinterpret_cast<LPARAM>(&packet), SMTO_ABORTIFHUNG,
                                        1000, &ignored);
                }
                CloseHandle(readEvent);
            }
        }

        CancelIoEx(pipe, nullptr);
        DisconnectNamedPipe(pipe);
        CloseHandle(connectEvent);
        CloseHandle(pipe);
    }

    LocalFree(descriptor);
    return 0;
}

void StopSignalPipeServer();

bool StartSignalPipeServer() {
    if (g_pipeThread) return true;
    g_pipeStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_pipeStopEvent) return false;
    g_pipeReadyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_pipeReadyEvent) {
        CloseHandle(g_pipeStopEvent);
        g_pipeStopEvent = nullptr;
        return false;
    }
    g_pipeThread = CreateThread(nullptr, 0, SignalPipeThreadProc, nullptr, 0, nullptr);
    if (!g_pipeThread) {
        CloseHandle(g_pipeReadyEvent);
        CloseHandle(g_pipeStopEvent);
        g_pipeReadyEvent = nullptr;
        g_pipeStopEvent = nullptr;
        return false;
    }
    HANDLE startupWaits[] = {g_pipeReadyEvent, g_pipeThread};
    const DWORD startupResult = WaitForMultipleObjects(2, startupWaits, FALSE, 1500);
    g_signalBridgeOnline = startupResult == WAIT_OBJECT_0;
    if (!g_signalBridgeOnline) StopSignalPipeServer();
    return g_signalBridgeOnline;
}

void StopSignalPipeServer() {
    if (!g_pipeThread) return;
    SetEvent(g_pipeStopEvent);
    WaitForSingleObject(g_pipeThread, 2000);
    CloseHandle(g_pipeThread);
    CloseHandle(g_pipeReadyEvent);
    CloseHandle(g_pipeStopEvent);
    g_pipeThread = nullptr;
    g_pipeReadyEvent = nullptr;
    g_pipeStopEvent = nullptr;
    g_signalBridgeOnline = false;
}

bool SendSignalToMain(const SignalPacket& packet, bool launchIfMissing) {
    if (SendSignalViaPipe(packet)) return true;
    HWND target = FindWindowW(kControllerClass, nullptr);
    if (!target && launchIfMissing) {
        LaunchMainProcess();
        for (int attempt = 0; attempt < 20 && !target; ++attempt) {
            Sleep(40);
            target = FindWindowW(kControllerClass, nullptr);
        }
    }
    if (!target) return false;
    COPYDATASTRUCT data{};
    data.dwData = kPacketTag;
    data.cbData = sizeof(packet);
    data.lpData = const_cast<SignalPacket*>(&packet);
    DWORD_PTR result = 0;
    return SendMessageTimeoutW(target, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data),
                               SMTO_ABORTIFHUNG, 500, &result) != 0;
}

struct LifecycleEvent {
    SignalKind kind = SignalKind::Ignore;
    std::wstring turn;
};

struct SessionLogCursor {
    ULONGLONG offset = 0;
    std::string linePrefix;
    bool prefixTruncated = false;
    std::wstring session;
    std::wstring project;
    std::wstring turn;
    std::wstring conversation;
};

bool IsJsonlPath(std::wstring_view path) {
    constexpr std::wstring_view extension = L".jsonl";
    if (path.size() < extension.size()) return false;
    const std::wstring_view suffix = path.substr(path.size() - extension.size());
    return _wcsnicmp(suffix.data(), extension.data(), extension.size()) == 0;
}

std::wstring FileStemFromPath(const std::wstring& path) {
    const std::size_t separator = path.find_last_of(L"\\/");
    std::wstring name = separator == std::wstring::npos ? path : path.substr(separator + 1);
    const std::size_t dot = name.find_last_of(L'.');
    if (dot != std::wstring::npos) name.resize(dot);
    return name;
}

LifecycleEvent ParseLifecycleEvent(const std::string& linePrefix) {
    LifecycleEvent event{};
    const std::size_t payloadPosition = linePrefix.find("\"payload\"");
    if (payloadPosition == std::string::npos) return event;
    const std::string payload = linePrefix.substr(payloadPosition);
    const std::string type = ExtractJsonString(payload, "type");
    if (type == "task_started") {
        event.kind = SignalKind::Running;
    } else if (type == "task_complete") {
        event.kind = SignalKind::Completed;
    } else if (type == "turn_aborted" || type == "task_failed") {
        event.kind = SignalKind::Failed;
    }
    if (event.kind != SignalKind::Ignore) {
        event.turn = Utf8ToWide(ExtractJsonString(payload, "turn_id"));
    }
    return event;
}

std::wstring ParseUserConversationPreview(const std::string& linePrefix) {
    if (ExtractJsonString(linePrefix, "type") != "response_item") return {};
    const std::size_t payloadPosition = linePrefix.find("\"payload\"");
    if (payloadPosition == std::string::npos) return {};
    const std::string payload = linePrefix.substr(payloadPosition);
    if (ExtractJsonString(payload, "type") != "message" ||
        ExtractJsonString(payload, "role") != "user") {
        return {};
    }
    return BuildConversationPreview(Utf8ToWide(ExtractJsonString(payload, "text")));
}

void UpdateSessionMetadata(const std::string& prefix, SessionLogCursor& cursor) {
    if (ExtractJsonString(prefix, "type") != "session_meta") return;
    const std::wstring session = Utf8ToWide(ExtractJsonString(prefix, "session_id"));
    if (!session.empty()) cursor.session = session;
    const std::wstring cwd = Utf8ToWide(ExtractJsonString(prefix, "cwd"));
    if (!cwd.empty()) cursor.project = ProjectNameFromPath(cwd);
}

void ReadSessionMetadataPrefix(const std::wstring& path, SessionLogCursor& cursor) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    std::array<char, 4096> buffer{};
    DWORD bytesRead = 0;
    if (ReadFile(file, buffer.data(), static_cast<DWORD>(buffer.size()), &bytesRead, nullptr) &&
        bytesRead > 0) {
        UpdateSessionMetadata(std::string(buffer.data(), bytesRead), cursor);
    }
    CloseHandle(file);
}

void DeliverSessionLifecycle(const std::wstring& path, const SessionLogCursor& cursor,
                             const LifecycleEvent& event) {
    if (event.kind == SignalKind::Ignore || !g_controller) return;
    SignalPacket packet{};
    packet.kind = event.kind;
    packet.source = SignalSource::CodexSessionLog;
    const std::wstring session = cursor.session.empty() ? FileStemFromPath(path) : cursor.session;
    const std::wstring project = cursor.project.empty() ? L"Codex" : cursor.project;
    wcsncpy_s(packet.session, session.c_str(), _TRUNCATE);
    wcsncpy_s(packet.turn, event.turn.c_str(), _TRUNCATE);
    wcsncpy_s(packet.project, project.c_str(), _TRUNCATE);
    wcsncpy_s(packet.conversation, cursor.conversation.c_str(), _TRUNCATE);
    DWORD_PTR ignored = 0;
    SendMessageTimeoutW(g_controller, kPipeSignalMessage, 0,
                        reinterpret_cast<LPARAM>(&packet), SMTO_ABORTIFHUNG,
                        1500, &ignored);
}

void ProcessSessionLogLine(const std::wstring& path, const std::string& prefix,
                           SessionLogCursor& cursor) {
    UpdateSessionMetadata(prefix, cursor);
    const LifecycleEvent event = ParseLifecycleEvent(prefix);
    if (event.kind != SignalKind::Ignore) {
        if (!event.turn.empty()) cursor.turn = event.turn;
        DeliverSessionLifecycle(path, cursor, event);
    }
    const std::wstring conversation = ParseUserConversationPreview(prefix);
    if (!conversation.empty() && conversation != cursor.conversation) {
        cursor.conversation = conversation;
        LifecycleEvent userMessage{};
        userMessage.kind = SignalKind::Running;
        userMessage.turn = cursor.turn;
        DeliverSessionLifecycle(path, cursor, userMessage);
    }
}

bool GetFileLength(const std::wstring& path, ULONGLONG& length) {
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data) ||
        (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }
    ULARGE_INTEGER size{};
    size.HighPart = data.nFileSizeHigh;
    size.LowPart = data.nFileSizeLow;
    length = size.QuadPart;
    return true;
}

void ProcessSessionLogFile(const std::wstring& path, SessionLogCursor& cursor) {
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ,
                              FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                              nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(file, &fileSize) || fileSize.QuadPart < 0) {
        CloseHandle(file);
        return;
    }
    const ULONGLONG target = static_cast<ULONGLONG>(fileSize.QuadPart);
    if (cursor.offset > target) {
        cursor = {};
    }
    LARGE_INTEGER position{};
    position.QuadPart = static_cast<LONGLONG>(cursor.offset);
    if (!SetFilePointerEx(file, position, nullptr, FILE_BEGIN)) {
        CloseHandle(file);
        return;
    }

    constexpr std::size_t prefixLimit = 4096;
    std::array<char, 64 * 1024> buffer{};
    while (cursor.offset < target) {
        const ULONGLONG remaining = target - cursor.offset;
        const DWORD requested = static_cast<DWORD>(
            std::min<ULONGLONG>(remaining, static_cast<ULONGLONG>(buffer.size())));
        DWORD bytesRead = 0;
        if (!ReadFile(file, buffer.data(), requested, &bytesRead, nullptr) || bytesRead == 0) break;
        cursor.offset += bytesRead;

        std::size_t positionInBuffer = 0;
        while (positionInBuffer < bytesRead) {
            const void* newlineAddress = std::memchr(
                buffer.data() + positionInBuffer, '\n', bytesRead - positionInBuffer);
            const std::size_t segmentEnd = newlineAddress
                ? static_cast<const char*>(newlineAddress) - buffer.data()
                : bytesRead;
            const std::size_t segmentLength = segmentEnd - positionInBuffer;
            if (!cursor.prefixTruncated && segmentLength > 0) {
                const std::size_t available = prefixLimit - cursor.linePrefix.size();
                const std::size_t copyLength = std::min(available, segmentLength);
                cursor.linePrefix.append(buffer.data() + positionInBuffer, copyLength);
                if (copyLength < segmentLength || cursor.linePrefix.size() >= prefixLimit) {
                    cursor.prefixTruncated = true;
                }
            }
            if (newlineAddress) {
                ProcessSessionLogLine(path, cursor.linePrefix, cursor);
                cursor.linePrefix.clear();
                cursor.prefixTruncated = false;
                positionInBuffer = segmentEnd + 1;
            } else {
                positionInBuffer = segmentEnd;
            }
        }
    }
    CloseHandle(file);
}

void EnumerateSessionLogFiles(const std::wstring& root, std::vector<std::wstring>& files) {
    std::vector<std::wstring> pending{root};
    while (!pending.empty()) {
        std::wstring directory = std::move(pending.back());
        pending.pop_back();
        WIN32_FIND_DATAW data{};
        const std::wstring pattern = directory + L"\\*";
        HANDLE search = FindFirstFileW(pattern.c_str(), &data);
        if (search == INVALID_HANDLE_VALUE) continue;
        do {
            if (wcscmp(data.cFileName, L".") == 0 || wcscmp(data.cFileName, L"..") == 0) {
                continue;
            }
            const std::wstring path = directory + L"\\" + data.cFileName;
            if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (!(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) pending.push_back(path);
            } else if (IsJsonlPath(path)) {
                files.push_back(path);
            }
        } while (FindNextFileW(search, &data));
        FindClose(search);
    }
}

DWORD WINAPI SessionWatcherThreadProc(void*) {
    const std::wstring root = GetSessionsRoot();
    if (root.empty()) return 1;
    const int createResult = SHCreateDirectoryExW(nullptr, root.c_str(), nullptr);
    if (createResult != ERROR_SUCCESS && createResult != ERROR_ALREADY_EXISTS &&
        createResult != ERROR_FILE_EXISTS) {
        return 2;
    }

    HANDLE directory = CreateFileW(
        root.c_str(), FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED, nullptr);
    if (directory == INVALID_HANDLE_VALUE) return 3;
    HANDLE changedEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!changedEvent) {
        CloseHandle(directory);
        return 4;
    }

    std::array<BYTE, 64 * 1024> changes{};
    OVERLAPPED overlapped{};
    overlapped.hEvent = changedEvent;
    const auto armWatcher = [&]() {
        ResetEvent(changedEvent);
        return ReadDirectoryChangesW(
            directory, changes.data(), static_cast<DWORD>(changes.size()), TRUE,
            FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE,
            nullptr, &overlapped, nullptr) != FALSE;
    };

    if (!armWatcher()) {
        CloseHandle(changedEvent);
        CloseHandle(directory);
        return 5;
    }
    SetEvent(g_sessionWatcherReadyEvent);

    std::unordered_map<std::wstring, SessionLogCursor> cursors;
    std::vector<std::wstring> existingFiles;
    EnumerateSessionLogFiles(root, existingFiles);
    for (const std::wstring& path : existingFiles) {
        SessionLogCursor cursor{};
        GetFileLength(path, cursor.offset);
        cursors.emplace(path, std::move(cursor));
    }

    HANDLE waits[] = {g_sessionWatcherStopEvent, changedEvent};
    while (WaitForSingleObject(g_sessionWatcherStopEvent, 0) == WAIT_TIMEOUT) {
        const DWORD wait = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
        if (wait == WAIT_OBJECT_0) break;
        if (wait != WAIT_OBJECT_0 + 1) break;

        DWORD bytes = 0;
        if (!GetOverlappedResult(directory, &overlapped, &bytes, FALSE)) break;
        std::size_t offset = 0;
        while (offset < bytes) {
            const auto* information = reinterpret_cast<const FILE_NOTIFY_INFORMATION*>(
                changes.data() + offset);
            const std::wstring relative(
                information->FileName,
                information->FileNameLength / sizeof(wchar_t));
            const std::wstring path = root + L"\\" + relative;
            if (IsJsonlPath(path)) {
                if (information->Action == FILE_ACTION_ADDED ||
                    information->Action == FILE_ACTION_RENAMED_NEW_NAME) {
                    cursors.erase(path);
                }
                SessionLogCursor& cursor = cursors[path];
                if (cursor.offset > 0 && cursor.session.empty()) {
                    ReadSessionMetadataPrefix(path, cursor);
                }
                ProcessSessionLogFile(path, cursor);
            }
            if (information->NextEntryOffset == 0) break;
            offset += information->NextEntryOffset;
        }
        ZeroMemory(&overlapped, sizeof(overlapped));
        overlapped.hEvent = changedEvent;
        if (!armWatcher()) break;
    }

    CancelIoEx(directory, &overlapped);
    CloseHandle(changedEvent);
    CloseHandle(directory);
    g_sessionWatcherOnline.store(false);
    if (g_controller) PostMessageW(g_controller, kWatcherStateMessage, 0, 0);
    return 0;
}

void StopSessionWatcher();

bool StartSessionWatcher() {
    if (g_sessionWatcherThread) return g_sessionWatcherOnline.load();
    g_sessionWatcherStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_sessionWatcherReadyEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_sessionWatcherStopEvent || !g_sessionWatcherReadyEvent) {
        if (g_sessionWatcherReadyEvent) CloseHandle(g_sessionWatcherReadyEvent);
        if (g_sessionWatcherStopEvent) CloseHandle(g_sessionWatcherStopEvent);
        g_sessionWatcherReadyEvent = nullptr;
        g_sessionWatcherStopEvent = nullptr;
        return false;
    }
    g_sessionWatcherThread = CreateThread(nullptr, 0, SessionWatcherThreadProc, nullptr, 0, nullptr);
    if (!g_sessionWatcherThread) {
        CloseHandle(g_sessionWatcherReadyEvent);
        CloseHandle(g_sessionWatcherStopEvent);
        g_sessionWatcherReadyEvent = nullptr;
        g_sessionWatcherStopEvent = nullptr;
        return false;
    }
    HANDLE startupWaits[] = {g_sessionWatcherReadyEvent, g_sessionWatcherThread};
    const DWORD startup = WaitForMultipleObjects(2, startupWaits, FALSE, 2500);
    g_sessionWatcherOnline.store(startup == WAIT_OBJECT_0);
    if (!g_sessionWatcherOnline.load()) StopSessionWatcher();
    return g_sessionWatcherOnline.load();
}

void StopSessionWatcher() {
    if (!g_sessionWatcherThread) return;
    SetEvent(g_sessionWatcherStopEvent);
    WaitForSingleObject(g_sessionWatcherThread, 3000);
    CloseHandle(g_sessionWatcherThread);
    CloseHandle(g_sessionWatcherReadyEvent);
    CloseHandle(g_sessionWatcherStopEvent);
    g_sessionWatcherThread = nullptr;
    g_sessionWatcherReadyEvent = nullptr;
    g_sessionWatcherStopEvent = nullptr;
    g_sessionWatcherOnline.store(false);
}

std::size_t ActiveSessionSlotCount() {
    return static_cast<std::size_t>(std::clamp(
        g_settings.taskCount, kMinimumTaskCount, kMaximumTaskCount));
}

std::size_t FindSessionSlot(const std::array<SessionSlot, kMaxSessionSlotCount>& slots,
                            std::wstring_view session, std::size_t slotCount) {
    if (session.empty()) return kNoSessionSlot;
    slotCount = std::min(slotCount, slots.size());
    for (std::size_t index = 0; index < slotCount; ++index) {
        if (slots[index].occupied && slots[index].session == session) return index;
    }
    return kNoSessionSlot;
}

bool IsCompletedDimmed(const SessionSlot& slot, ULONGLONG now, int delaySeconds) {
    if (!slot.occupied || slot.state != SignalKind::Completed || delaySeconds <= 0) return false;
    const ULONGLONG delay = static_cast<ULONGLONG>(delaySeconds) * 1000ULL;
    return now >= slot.updatedAt && now - slot.updatedAt >= delay;
}

std::size_t SelectSlotForNewSession(
    const std::array<SessionSlot, kMaxSessionSlotCount>& slots,
    std::size_t slotCount, ULONGLONG now, int dimDelaySeconds) {
    slotCount = std::min(slotCount, slots.size());
    for (std::size_t index = 0; index < slotCount; ++index) {
        if (!slots[index].occupied) return index;
    }

    std::size_t oldestIdle = kNoSessionSlot;
    for (std::size_t index = 0; index < slotCount; ++index) {
        if (slots[index].state != SignalKind::Idle) continue;
        if (oldestIdle == kNoSessionSlot || slots[index].updatedAt < slots[oldestIdle].updatedAt) {
            oldestIdle = index;
        }
    }
    if (oldestIdle != kNoSessionSlot) return oldestIdle;

    std::size_t oldestDimmed = kNoSessionSlot;
    for (std::size_t index = 0; index < slotCount; ++index) {
        if (!IsCompletedDimmed(slots[index], now, dimDelaySeconds)) continue;
        if (oldestDimmed == kNoSessionSlot ||
            slots[index].updatedAt < slots[oldestDimmed].updatedAt) {
            oldestDimmed = index;
        }
    }
    return oldestDimmed;
}

int StatePriority(SignalKind state) {
    switch (state) {
        case SignalKind::NeedsInput: return 4;
        case SignalKind::Failed: return 3;
        case SignalKind::Completed: return 2;
        case SignalKind::Running: return 1;
        default: return 0;
    }
}

SignalKind CalculateDisplayState() {
    if (g_previewActive) return g_previewState;
    SignalKind selected = SignalKind::Idle;
    const std::size_t slotCount = ActiveSessionSlotCount();
    for (std::size_t index = 0; index < slotCount; ++index) {
        const SessionSlot& slot = g_sessionSlots[index];
        if (slot.occupied && StatePriority(slot.state) > StatePriority(selected)) {
            selected = slot.state;
        }
    }
    return selected;
}

LightStyleSlot SlotForState(SignalKind state) {
    switch (state) {
        case SignalKind::NeedsInput: return LightStyleSlot::NeedsInput;
        case SignalKind::Completed: return LightStyleSlot::Completed;
        case SignalKind::Failed: return LightStyleSlot::Failed;
        case SignalKind::Running:
        default: return LightStyleSlot::Running;
    }
}

const StateStyle& StyleForState(SignalKind state) {
    return StyleAt(g_settings, SlotForState(state));
}

COLORREF ColorForState(SignalKind state) {
    return state == SignalKind::Idle ? RGB(0, 0, 0) : StyleForState(state).color;
}

COLORREF ScaleColor(COLORREF color, double factor) {
    const BYTE red = static_cast<BYTE>(std::clamp(GetRValue(color) * factor, 0.0, 255.0));
    const BYTE green = static_cast<BYTE>(std::clamp(GetGValue(color) * factor, 0.0, 255.0));
    const BYTE blue = static_cast<BYTE>(std::clamp(GetBValue(color) * factor, 0.0, 255.0));
    return RGB(red, green, blue);
}

double StateBrightnessFactor(SignalKind state, ULONGLONG tick) {
    if (g_directEditMode) return 1.0;
    const StateStyle& style = StyleForState(state);
    const int period = std::max(100, style.periodMs);
    double factor = static_cast<double>(g_settings.brightnessPercent) / 100.0;
    constexpr double pi = 3.14159265358979323846;
    switch (style.effect) {
        case LightEffect::Breathe: {
            const double phase = static_cast<double>(tick % period) / static_cast<double>(period);
            const double wave = 0.5 - 0.5 * std::cos(phase * 2.0 * pi);
            factor *= 0.28 + 0.72 * wave;
            break;
        }
        case LightEffect::Blink: {
            const double phase = static_cast<double>(tick % period) / static_cast<double>(period);
            factor *= phase < 0.5 ? 1.0 : 0.14;
            break;
        }
        case LightEffect::Steady:
        default:
            break;
    }
    return factor;
}

RECT SegmentRect(const RECT& rect, std::size_t index, std::size_t slotCount) {
    RECT segment = rect;
    slotCount = std::max<std::size_t>(1, slotCount);
    const bool horizontal = g_settings.position == BarPosition::Top ||
                            g_settings.position == BarPosition::Bottom;
    if (horizontal) {
        const int width = rect.right - rect.left;
        segment.left = rect.left + width * static_cast<int>(index) /
                                   static_cast<int>(slotCount);
        segment.right = rect.left + width * static_cast<int>(index + 1) /
                                    static_cast<int>(slotCount);
    } else {
        const int height = rect.bottom - rect.top;
        segment.top = rect.top + height * static_cast<int>(index) /
                                 static_cast<int>(slotCount);
        segment.bottom = rect.top + height * static_cast<int>(index + 1) /
                                    static_cast<int>(slotCount);
    }
    return segment;
}

std::wstring SessionDisplayName(const SessionSlot& slot) {
    std::wstring label = slot.project.empty() ? L"未命名项目" : slot.project;
    if (!slot.conversation.empty()) label += L" - " + slot.conversation;
    return label;
}

void FillLightSegment(HDC dc, const RECT& rect, COLORREF color) {
    if (!g_settings.gradient) {
        HBRUSH brush = CreateSolidBrush(color);
        FillRect(dc, &rect, brush);
        DeleteObject(brush);
        return;
    }

    constexpr int bands = 8;
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    for (int band = 0; band < bands; ++band) {
        const double factor = 1.0 - 0.77 * static_cast<double>(band) / (bands - 1);
        RECT part = rect;
        switch (g_settings.position) {
            case BarPosition::Top:
                part.top = rect.top + (height * band) / bands;
                part.bottom = rect.top + (height * (band + 1)) / bands;
                break;
            case BarPosition::Bottom:
                part.top = rect.bottom - (height * (band + 1)) / bands;
                part.bottom = rect.bottom - (height * band) / bands;
                break;
            case BarPosition::Left:
                part.left = rect.left + (width * band) / bands;
                part.right = rect.left + (width * (band + 1)) / bands;
                break;
            case BarPosition::Right:
                part.left = rect.right - (width * (band + 1)) / bands;
                part.right = rect.right - (width * band) / bands;
                break;
        }
        HBRUSH brush = CreateSolidBrush(ScaleColor(color, factor));
        FillRect(dc, &part, brush);
        DeleteObject(brush);
    }
}

void PaintOverlay(HWND window) {
    PAINTSTRUCT paint{};
    HDC paintDc = BeginPaint(window, &paint);
    RECT rect{};
    GetClientRect(window, &rect);
    HDC bufferDc = CreateCompatibleDC(paintDc);
    HBITMAP bufferBitmap = bufferDc
        ? CreateCompatibleBitmap(paintDc, std::max(1L, rect.right), std::max(1L, rect.bottom))
        : nullptr;
    HGDIOBJ oldBitmap = nullptr;
    HDC dc = paintDc;
    if (bufferDc && bufferBitmap) {
        oldBitmap = SelectObject(bufferDc, bufferBitmap);
        dc = bufferDc;
    } else if (bufferDc) {
        DeleteDC(bufferDc);
        bufferDc = nullptr;
    }
    const ULONGLONG tick = GetTickCount64();
    const bool horizontal = g_settings.position == BarPosition::Top ||
                            g_settings.position == BarPosition::Bottom;
    const int minorSize = horizontal ? rect.bottom - rect.top : rect.right - rect.left;
    const int majorSize = horizontal ? rect.right - rect.left : rect.bottom - rect.top;
    const std::size_t slotCount = ActiveSessionSlotCount();
    const bool showLabels = horizontal && minorSize >= 18 &&
                            majorSize / static_cast<int>(slotCount) >= 72;

    for (std::size_t index = 0; index < slotCount; ++index) {
        const SessionSlot& slot = g_sessionSlots[index];
        const bool occupied = g_previewActive || slot.occupied;
        const SignalKind state = g_previewActive ? g_previewState : slot.state;
        double factor = occupied ? StateBrightnessFactor(state, tick) : 1.0;
        if (!g_previewActive && IsCompletedDimmed(
                slot, tick, g_settings.completedDimDelaySeconds)) {
            factor *= 0.22;
        }
        const COLORREF color = occupied
            ? ScaleColor(ColorForState(state), factor)
            : RGB(7, 8, 11);
        RECT segment = SegmentRect(rect, index, slotCount);
        FillLightSegment(dc, segment, color);

        if (showLabels && occupied) {
            std::wstring label = std::to_wstring(index + 1) + L"  ";
            label += g_previewActive ? L"预览" : SessionDisplayName(slot);
            RECT textRect = segment;
            if (horizontal) {
                InflateRect(&textRect, -8, 0);
            } else {
                InflateRect(&textRect, -3, -6);
            }
            SetBkMode(dc, TRANSPARENT);
            HFONT oldFont = reinterpret_cast<HFONT>(SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT)));
            SetTextColor(dc, RGB(248, 249, 252));
            DrawTextW(dc, label.c_str(), -1, &textRect,
                      DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            SelectObject(dc, oldFont);
        }
    }

    HBRUSH separatorBrush = CreateSolidBrush(RGB(20, 21, 25));
    for (std::size_t index = 1; index < slotCount; ++index) {
        RECT separator = SegmentRect(rect, index, slotCount);
        if (horizontal) {
            separator.right = std::min(separator.right, separator.left + 2);
        } else {
            separator.bottom = std::min(separator.bottom, separator.top + 2);
        }
        FillRect(dc, &separator, separatorBrush);
    }
    DeleteObject(separatorBrush);

    if (g_directEditMode) {
        HPEN outline = CreatePen(PS_SOLID, 2, RGB(255, 255, 255));
        HGDIOBJ oldPen = SelectObject(dc, outline);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RECT border = rect;
        InflateRect(&border, -1, -1);
        RoundRect(dc, border.left, border.top, border.right, border.bottom, 8, 8);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(outline);

        const int handle = std::clamp(
            std::min(static_cast<int>(rect.right), static_cast<int>(rect.bottom)) / 2, 2, 5);
        constexpr std::array<std::pair<double, double>, 8> positions{{
            {0.0, 0.0}, {0.5, 0.0}, {1.0, 0.0}, {0.0, 0.5},
            {1.0, 0.5}, {0.0, 1.0}, {0.5, 1.0}, {1.0, 1.0}
        }};
        HBRUSH handleBrush = CreateSolidBrush(RGB(255, 255, 255));
        HGDIOBJ oldHandleBrush = SelectObject(dc, handleBrush);
        HGDIOBJ oldHandlePen = SelectObject(dc, GetStockObject(WHITE_PEN));
        for (const auto& [xFactor, yFactor] : positions) {
            const int centerX = static_cast<int>((rect.right - 1) * xFactor);
            const int centerY = static_cast<int>((rect.bottom - 1) * yFactor);
            Ellipse(dc, centerX - handle, centerY - handle,
                    centerX + handle + 1, centerY + handle + 1);
        }
        SelectObject(dc, oldHandlePen);
        SelectObject(dc, oldHandleBrush);
        DeleteObject(handleBrush);
    }
    if (bufferDc && bufferBitmap) {
        BitBlt(paintDc, paint.rcPaint.left, paint.rcPaint.top,
               paint.rcPaint.right - paint.rcPaint.left,
               paint.rcPaint.bottom - paint.rcPaint.top,
               bufferDc, paint.rcPaint.left, paint.rcPaint.top, SRCCOPY);
        SelectObject(bufferDc, oldBitmap);
        DeleteObject(bufferBitmap);
        DeleteDC(bufferDc);
    }
    EndPaint(window, &paint);
}

OverlayDragMode HitTestOverlayHandle(HWND window, POINT point) {
    RECT rect{};
    GetClientRect(window, &rect);
    const int width = rect.right - rect.left;
    const int height = rect.bottom - rect.top;
    const int threshold = std::clamp(std::min(width, height) / 3, 3, 9);
    const bool left = point.x <= threshold;
    const bool right = point.x >= width - threshold;
    const bool top = point.y <= threshold;
    const bool bottom = point.y >= height - threshold;
    if (left && top) return OverlayDragMode::TopLeft;
    if (right && top) return OverlayDragMode::TopRight;
    if (left && bottom) return OverlayDragMode::BottomLeft;
    if (right && bottom) return OverlayDragMode::BottomRight;
    if (left) return OverlayDragMode::Left;
    if (right) return OverlayDragMode::Right;
    if (top) return OverlayDragMode::Top;
    if (bottom) return OverlayDragMode::Bottom;
    return OverlayDragMode::Move;
}

HCURSOR CursorForDragMode(OverlayDragMode mode) {
    switch (mode) {
        case OverlayDragMode::Left:
        case OverlayDragMode::Right: return LoadCursorW(nullptr, IDC_SIZEWE);
        case OverlayDragMode::Top:
        case OverlayDragMode::Bottom: return LoadCursorW(nullptr, IDC_SIZENS);
        case OverlayDragMode::TopLeft:
        case OverlayDragMode::BottomRight: return LoadCursorW(nullptr, IDC_SIZENWSE);
        case OverlayDragMode::TopRight:
        case OverlayDragMode::BottomLeft: return LoadCursorW(nullptr, IDC_SIZENESW);
        case OverlayDragMode::Move: return LoadCursorW(nullptr, IDC_SIZEALL);
        default: return LoadCursorW(nullptr, IDC_ARROW);
    }
}

void BeginOverlayDrag(HWND window, POINT clientPoint) {
    if (!g_directEditMode) return;
    g_overlayDrag = {};
    g_overlayDrag.window = window;
    g_overlayDrag.mode = HitTestOverlayHandle(window, clientPoint);
    GetCursorPos(&g_overlayDrag.startCursor);
    GetWindowRect(window, &g_overlayDrag.startRect);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info)) {
        g_overlayDrag.monitorRect = info.rcMonitor;
    }
    SetCapture(window);
    SetCursor(CursorForDragMode(g_overlayDrag.mode));
}

void ClampMovedRect(RECT& rect, const RECT& bounds) {
    const LONG width = rect.right - rect.left;
    const LONG height = rect.bottom - rect.top;
    if (rect.left < bounds.left) OffsetRect(&rect, bounds.left - rect.left, 0);
    if (rect.right > bounds.right) OffsetRect(&rect, bounds.right - rect.right, 0);
    if (rect.top < bounds.top) OffsetRect(&rect, 0, bounds.top - rect.top);
    if (rect.bottom > bounds.bottom) OffsetRect(&rect, 0, bounds.bottom - rect.bottom);
    if (width > bounds.right - bounds.left) {
        rect.left = bounds.left;
        rect.right = bounds.right;
    }
    if (height > bounds.bottom - bounds.top) {
        rect.top = bounds.top;
        rect.bottom = bounds.bottom;
    }
}

void UpdateOverlayDrag() {
    if (!g_overlayDrag.window || g_overlayDrag.mode == OverlayDragMode::None) return;
    POINT cursor{};
    GetCursorPos(&cursor);
    const int dx = cursor.x - g_overlayDrag.startCursor.x;
    const int dy = cursor.y - g_overlayDrag.startCursor.y;
    RECT rect = g_overlayDrag.startRect;
    const bool horizontal = g_settings.position == BarPosition::Top ||
                            g_settings.position == BarPosition::Bottom;
    const int minimumWidth = horizontal ? 80 : 2;
    const int minimumHeight = horizontal ? 2 : 80;

    const auto movesLeft = [](OverlayDragMode mode) {
        return mode == OverlayDragMode::Left || mode == OverlayDragMode::TopLeft ||
               mode == OverlayDragMode::BottomLeft;
    };
    const auto movesRight = [](OverlayDragMode mode) {
        return mode == OverlayDragMode::Right || mode == OverlayDragMode::TopRight ||
               mode == OverlayDragMode::BottomRight;
    };
    const auto movesTop = [](OverlayDragMode mode) {
        return mode == OverlayDragMode::Top || mode == OverlayDragMode::TopLeft ||
               mode == OverlayDragMode::TopRight;
    };
    const auto movesBottom = [](OverlayDragMode mode) {
        return mode == OverlayDragMode::Bottom || mode == OverlayDragMode::BottomLeft ||
               mode == OverlayDragMode::BottomRight;
    };

    if (g_overlayDrag.mode == OverlayDragMode::Move) {
        OffsetRect(&rect, dx, dy);
        ClampMovedRect(rect, g_overlayDrag.monitorRect);
    } else {
        if (movesLeft(g_overlayDrag.mode)) rect.left += dx;
        if (movesRight(g_overlayDrag.mode)) rect.right += dx;
        if (movesTop(g_overlayDrag.mode)) rect.top += dy;
        if (movesBottom(g_overlayDrag.mode)) rect.bottom += dy;
        rect.left = std::max(rect.left, g_overlayDrag.monitorRect.left);
        rect.right = std::min(rect.right, g_overlayDrag.monitorRect.right);
        rect.top = std::max(rect.top, g_overlayDrag.monitorRect.top);
        rect.bottom = std::min(rect.bottom, g_overlayDrag.monitorRect.bottom);
        if (rect.right - rect.left < minimumWidth) {
            if (movesLeft(g_overlayDrag.mode)) rect.left = rect.right - minimumWidth;
            else rect.right = rect.left + minimumWidth;
        }
        if (rect.bottom - rect.top < minimumHeight) {
            if (movesTop(g_overlayDrag.mode)) rect.top = rect.bottom - minimumHeight;
            else rect.bottom = rect.top + minimumHeight;
        }
    }
    SetWindowPos(g_overlayDrag.window, HWND_TOPMOST, rect.left, rect.top,
                 rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

void CommitOverlayGeometry(HWND window) {
    RECT rect{};
    GetWindowRect(window, &rect);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &info)) return;
    const bool horizontal = g_settings.position == BarPosition::Top ||
                            g_settings.position == BarPosition::Bottom;
    const int monitorMajor = horizontal ? info.rcMonitor.right - info.rcMonitor.left
                                        : info.rcMonitor.bottom - info.rcMonitor.top;
    const int major = horizontal ? rect.right - rect.left : rect.bottom - rect.top;
    const int minor = horizontal ? rect.bottom - rect.top : rect.right - rect.left;
    const int monitorCenter = horizontal ? (info.rcMonitor.left + info.rcMonitor.right) / 2
                                         : (info.rcMonitor.top + info.rcMonitor.bottom) / 2;
    const int barCenter = horizontal ? (rect.left + rect.right) / 2
                                     : (rect.top + rect.bottom) / 2;

    g_settings.lengthPercent = std::clamp(
        static_cast<int>(std::lround(100.0 * major / std::max(1, monitorMajor))), 5, 100);
    g_settings.thickness = std::clamp(minor, 2, 160);
    g_settings.axisOffset = std::clamp(barCenter - monitorCenter, -4000, 4000);
    switch (g_settings.position) {
        case BarPosition::Top: g_settings.edgeOffset = rect.top - info.rcMonitor.top; break;
        case BarPosition::Bottom: g_settings.edgeOffset = info.rcMonitor.bottom - rect.bottom; break;
        case BarPosition::Left: g_settings.edgeOffset = rect.left - info.rcMonitor.left; break;
        case BarPosition::Right: g_settings.edgeOffset = info.rcMonitor.right - rect.right; break;
    }
    NormalizeSettings(g_settings);
    g_settingsDraft = g_settings;
    PostMessageW(g_controller, kGeometryChangedMessage, 0, 0);
}

LRESULT CALLBACK OverlayWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_PAINT:
            PaintOverlay(window);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_NCHITTEST:
            return g_directEditMode ? HTCLIENT : HTTRANSPARENT;
        case WM_MOUSEACTIVATE:
            return g_directEditMode ? MA_ACTIVATE : MA_NOACTIVATE;
        case WM_SETCURSOR:
            if (g_directEditMode) {
                POINT point{};
                GetCursorPos(&point);
                ScreenToClient(window, &point);
                SetCursor(CursorForDragMode(HitTestOverlayHandle(window, point)));
                return TRUE;
            }
            break;
        case WM_LBUTTONDOWN: {
            POINT point{GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            BeginOverlayDrag(window, point);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (GetCapture() == window) UpdateOverlayDrag();
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == window) {
                ReleaseCapture();
                CommitOverlayGeometry(window);
                g_overlayDrag = {};
            }
            return 0;
        case WM_CAPTURECHANGED:
            if (reinterpret_cast<HWND>(lParam) != window) g_overlayDrag = {};
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

BOOL CALLBACK CreateOverlayForMonitor(HMONITOR monitor, HDC, LPRECT, LPARAM) {
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!GetMonitorInfoW(monitor, &info)) return TRUE;
    if (g_settings.monitorMode == MonitorMode::Primary && !(info.dwFlags & MONITORINFOF_PRIMARY)) {
        return TRUE;
    }

    const bool horizontal = g_settings.position == BarPosition::Top ||
                            g_settings.position == BarPosition::Bottom;
    const int monitorWidth = info.rcMonitor.right - info.rcMonitor.left;
    const int monitorHeight = info.rcMonitor.bottom - info.rcMonitor.top;
    const int majorAvailable = horizontal ? monitorWidth : monitorHeight;
    const int minorAvailable = horizontal ? monitorHeight : monitorWidth;
    const int major = std::max(24, majorAvailable * g_settings.lengthPercent / 100);
    const int minor = std::clamp(g_settings.thickness, 2, minorAvailable);
    const int offset = std::clamp(g_settings.edgeOffset, 0, std::max(0, minorAvailable - minor));

    int x = info.rcMonitor.left;
    int y = info.rcMonitor.top;
    int width = horizontal ? major : minor;
    int height = horizontal ? minor : major;
    if (horizontal) {
        x += std::clamp((monitorWidth - width) / 2 + g_settings.axisOffset,
                        0, std::max(0, monitorWidth - width));
        if (g_settings.position == BarPosition::Top) {
            y += offset;
        } else {
            y = info.rcMonitor.bottom - offset - height;
        }
    } else {
        y += std::clamp((monitorHeight - height) / 2 + g_settings.axisOffset,
                        0, std::max(0, monitorHeight - height));
        if (g_settings.position == BarPosition::Left) {
            x += offset;
        } else {
            x = info.rcMonitor.right - offset - width;
        }
    }

    DWORD overlayExStyle = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED;
    if (!g_directEditMode) overlayExStyle |= WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
    HWND overlay = CreateWindowExW(
        overlayExStyle,
        kOverlayClass, g_directEditMode ? L"Codex Task Light — 拖动调整" : L"", WS_POPUP,
        x, y, width, height,
        nullptr, nullptr, g_instance, nullptr);
    if (overlay) {
        if (g_settings.shape != BarShape::Rectangle) {
            const int radius = g_settings.shape == BarShape::Capsule
                ? std::max(2, std::min(width, height))
                : std::max(2, std::min(g_settings.cornerRadius * 2, std::min(width, height)));
            HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, radius, radius);
            if (region && !SetWindowRgn(overlay, region, FALSE)) DeleteObject(region);
        }
        SetLayeredWindowAttributes(overlay, 0, 255, LWA_ALPHA);
        g_overlays.push_back(overlay);
    }
    return TRUE;
}

void RecreateOverlays() {
    for (HWND overlay : g_overlays) DestroyWindow(overlay);
    g_overlays.clear();
    EnumDisplayMonitors(nullptr, nullptr, CreateOverlayForMonitor, 0);
    if (g_displayState != SignalKind::Idle) {
        for (HWND overlay : g_overlays) {
            InvalidateRect(overlay, nullptr, FALSE);
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }
    }
}

std::wstring StateLabel(SignalKind state) {
    switch (state) {
        case SignalKind::Running: return L"正在运行";
        case SignalKind::NeedsInput: return L"等待你的操作";
        case SignalKind::Completed: return L"任务已完成";
        case SignalKind::Failed: return L"任务遇到问题";
        default: return L"空闲";
    }
}

HICON LoadApplicationIcon(int width, int height) {
    return reinterpret_cast<HICON>(LoadImageW(
        g_instance, MAKEINTRESOURCEW(IDI_CODEX_TASK_LIGHT), IMAGE_ICON,
        width, height, LR_DEFAULTCOLOR | LR_SHARED));
}

void AddTrayIcon() {
    g_tray = {};
    g_tray.cbSize = sizeof(g_tray);
    g_tray.hWnd = g_controller;
    g_tray.uID = 1;
    g_tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    g_tray.uCallbackMessage = kTrayMessage;
    g_tray.hIcon = LoadApplicationIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    wcscpy_s(g_tray.szTip, L"Codex Task Light — 空闲");
    Shell_NotifyIconW(NIM_ADD, &g_tray);
    g_tray.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g_tray);
}

void UpdateTrayTooltip() {
    std::wstring tooltip = L"Codex Task Light";
    const std::size_t slotCount = ActiveSessionSlotCount();
    for (std::size_t index = 0; index < slotCount; ++index) {
        const SessionSlot& slot = g_sessionSlots[index];
        if (!slot.occupied || slot.state == SignalKind::Idle) continue;
        tooltip += L" | " + std::to_wstring(index + 1) + L":";
        tooltip += SessionDisplayName(slot);
        tooltip += L" " + StateLabel(slot.state);
    }
    if (tooltip == L"Codex Task Light") tooltip += L" — 空闲";
    wcsncpy_s(g_tray.szTip, tooltip.c_str(), _TRUNCATE);
    g_tray.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &g_tray);
}

bool HasAnimatedSlot() {
    if (g_previewActive) return StyleForState(g_previewState).effect != LightEffect::Steady;
    const std::size_t slotCount = ActiveSessionSlotCount();
    for (std::size_t index = 0; index < slotCount; ++index) {
        const SessionSlot& slot = g_sessionSlots[index];
        if (slot.occupied && slot.state != SignalKind::Idle &&
            StyleForState(slot.state).effect != LightEffect::Steady) {
            return true;
        }
    }
    return false;
}

bool HasPendingCompletionDim() {
    if (g_previewActive || g_settings.completedDimDelaySeconds <= 0) return false;
    const ULONGLONG now = GetTickCount64();
    return std::any_of(g_sessionSlots.begin(),
        g_sessionSlots.begin() + static_cast<std::ptrdiff_t>(ActiveSessionSlotCount()),
        [&](const SessionSlot& slot) {
            return slot.occupied && slot.state == SignalKind::Completed &&
                   !IsCompletedDimmed(slot, now, g_settings.completedDimDelaySeconds);
        });
}

void RefreshDisplay();
void UpdateConnectionUi();

void UpdateAnimation() {
    if (g_displayState == SignalKind::Idle) return;
    for (HWND overlay : g_overlays) {
        InvalidateRect(overlay, nullptr, FALSE);
        UpdateWindow(overlay);
    }
    if (!HasAnimatedSlot() && !HasPendingCompletionDim()) {
        KillTimer(g_controller, kAnimationTimer);
    }
}

void RefreshDisplay() {
    const SignalKind next = CalculateDisplayState();
    g_displayState = next;

    if (next == SignalKind::Idle) {
        KillTimer(g_controller, kAnimationTimer);
        for (HWND overlay : g_overlays) ShowWindow(overlay, SW_HIDE);
    } else {
        KillTimer(g_controller, kAnimationTimer);
        if (!g_directEditMode && HasAnimatedSlot()) {
            SetTimer(g_controller, kAnimationTimer, 33, nullptr);
        } else if (HasPendingCompletionDim()) {
            SetTimer(g_controller, kAnimationTimer, 250, nullptr);
        }
        for (HWND overlay : g_overlays) {
            SetWindowPos(overlay, HWND_TOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
            InvalidateRect(overlay, nullptr, FALSE);
            UpdateWindow(overlay);
        }
    }
    UpdateTrayTooltip();
}

void ApplySignal(const SignalPacket& packet) {
    if (packet.kind == SignalKind::Ignore) return;
    if (packet.source == SignalSource::CodexHook && g_sessionWatcherOnline.load() &&
        (packet.kind == SignalKind::Running || packet.kind == SignalKind::Completed)) {
        return; // The session log is authoritative; avoid duplicate Hook start/stop events.
    }
    const bool realCodexEvent = packet.source == SignalSource::CodexHook ||
                                packet.source == SignalSource::CodexSessionLog;
    if (realCodexEvent) {
        g_lastSignalSource = packet.source;
        g_lastLiveState = packet.kind;
        ++g_realEventCount;
        if (packet.session[0] != L'\0' && !g_codexVerifiedThisRun) {
            g_codexVerifiedThisRun = true;
        }
        UpdateConnectionUi();
    }
    const std::wstring session = packet.session;
    if (packet.kind == SignalKind::SessionEnd) {
        if (session.empty()) return;
        const std::size_t index = FindSessionSlot(
            g_sessionSlots, session, ActiveSessionSlotCount());
        if (index != kNoSessionSlot) g_sessionSlots[index] = {};
        RefreshDisplay();
        if (realCodexEvent) WriteRuntimeStatus();
        return;
    }
    if (packet.kind == SignalKind::Idle) {
        g_sessionSlots = {};
        RefreshDisplay();
        if (realCodexEvent) WriteRuntimeStatus();
        return;
    }

    const std::wstring stableSession = session.empty() ? L"__manual_session__" : session;
    const ULONGLONG now = GetTickCount64();
    const std::size_t slotCount = ActiveSessionSlotCount();
    std::size_t index = FindSessionSlot(g_sessionSlots, stableSession, slotCount);
    if (index == kNoSessionSlot) {
        index = SelectSlotForNewSession(
            g_sessionSlots, slotCount, now, g_settings.completedDimDelaySeconds);
    }
    if (index == kNoSessionSlot) return;

    SessionSlot& slot = g_sessionSlots[index];
    const bool sameSession = slot.occupied && slot.session == stableSession;
    const std::wstring previousProject = sameSession ? slot.project : std::wstring{};
    const std::wstring previousConversation = sameSession ? slot.conversation : std::wstring{};
    slot.occupied = true;
    slot.state = packet.kind;
    slot.session = stableSession;
    slot.turn = packet.turn;
    slot.project = packet.project[0] != L'\0' ? packet.project : previousProject;
    slot.conversation = packet.conversation[0] != L'\0'
        ? packet.conversation : previousConversation;
    if (slot.project.empty()) slot.project = L"会话 " + std::to_wstring(index + 1);
    slot.updatedAt = now;
    RefreshDisplay();
    if (realCodexEvent) WriteRuntimeStatus();
}

void AcknowledgeAttention() {
    const std::size_t slotCount = ActiveSessionSlotCount();
    for (std::size_t index = 0; index < slotCount; ++index) {
        SessionSlot& slot = g_sessionSlots[index];
        if (slot.occupied && slot.state != SignalKind::Running) {
            slot.state = SignalKind::Idle;
            slot.updatedAt = GetTickCount64();
        }
    }
    RefreshDisplay();
}

void ReconcileSessionSlotsToTaskCount() {
    std::array<SessionSlot, kMaxSessionSlotCount> compacted{};
    const std::size_t slotCount = ActiveSessionSlotCount();
    std::size_t destination = 0;
    for (SessionSlot& slot : g_sessionSlots) {
        if (!slot.occupied || destination >= slotCount) continue;
        compacted[destination++] = std::move(slot);
    }
    g_sessionSlots = std::move(compacted);
}

SignalPacket TestPacket(SignalKind kind) {
    SignalPacket packet{};
    packet.kind = kind;
    wcscpy_s(packet.session, L"__task_light_test__");
    wcscpy_s(packet.turn, L"__task_light_test__");
    wcscpy_s(packet.project, L"灯条测试");
    wcscpy_s(packet.conversation, L"测试对话摘要");
    return packet;
}

int ScaleForDpi(HWND window, int logicalPixels) {
    const UINT dpi = window ? GetDpiForWindow(window) : GetDpiForSystem();
    return MulDiv(logicalPixels, static_cast<int>(dpi), 96);
}

void ApplyModernWindowEffects(HWND window, bool popup) {
    const BOOL darkMode = FALSE;
    DwmSetWindowAttribute(window, DWMWA_USE_IMMERSIVE_DARK_MODE,
                          &darkMode, sizeof(darkMode));
    const DWM_WINDOW_CORNER_PREFERENCE corners = popup ? DWMWCP_ROUNDSMALL : DWMWCP_ROUND;
    DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE,
                          &corners, sizeof(corners));
    const DWM_SYSTEMBACKDROP_TYPE backdrop = DWMSBT_TRANSIENTWINDOW;
    const HRESULT backdropResult = DwmSetWindowAttribute(
        window, DWMWA_SYSTEMBACKDROP_TYPE, &backdrop, sizeof(backdrop));
    if (!popup) g_glassEnabled = SUCCEEDED(backdropResult);
}

void SetControlFont(HWND control, HFONT font) {
    if (control && font) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
}

RECT LogicalRect(HWND window, int left, int top, int right, int bottom) {
    return RECT{ScaleForDpi(window, left), ScaleForDpi(window, top),
                ScaleForDpi(window, right), ScaleForDpi(window, bottom)};
}

void DrawRoundedCard(HDC dc, const RECT& rect, COLORREF fill, COLORREF border, int radius) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
}

COLORREF ConnectionHeroColor() {
    if (g_codexVerifiedThisRun) return RGB(235, 250, 243);
    if (g_sessionWatcherOnline.load()) return RGB(239, 248, 255);
    if (g_connectionSnapshot == ConnectionState::Connected) {
        return g_signalBridgeOnline ? RGB(255, 248, 232) : RGB(255, 239, 239);
    }
    if (g_connectionSnapshot == ConnectionState::NeedsRepair ||
        g_connectionSnapshot == ConnectionState::Conflict) {
        return RGB(255, 248, 232);
    }
    return RGB(239, 248, 255);
}

void PaintSettingsSurface(HWND window) {
    PAINTSTRUCT paint{};
    HDC paintDc = BeginPaint(window, &paint);
    RECT client{};
    GetClientRect(window, &client);
    HDC bufferDc = CreateCompatibleDC(paintDc);
    HBITMAP bufferBitmap = bufferDc
        ? CreateCompatibleBitmap(paintDc, std::max(1L, client.right), std::max(1L, client.bottom))
        : nullptr;
    HGDIOBJ oldBitmap = nullptr;
    HDC dc = paintDc;
    if (bufferDc && bufferBitmap) {
        oldBitmap = SelectObject(bufferDc, bufferBitmap);
        dc = bufferDc;
    } else if (bufferDc) {
        DeleteDC(bufferDc);
        bufferDc = nullptr;
    }
    HBRUSH background = g_footerBrush ? g_footerBrush : GetSysColorBrush(COLOR_WINDOW);
    FillRect(dc, &client, background);

    const int radius = ScaleForDpi(window, 18);
    DrawRoundedCard(dc, LogicalRect(window, 16, 14, 884, 104),
                    ConnectionHeroColor(), RGB(210, 224, 236), radius);
    DrawRoundedCard(dc, LogicalRect(window, 16, 116, 884, 356),
                    RGB(250, 252, 255), RGB(218, 226, 237), radius);
    DrawRoundedCard(dc, LogicalRect(window, 16, 368, 884, 568),
                    RGB(250, 252, 255), RGB(218, 226, 237), radius);
    DrawRoundedCard(dc, LogicalRect(window, 16, 580, 884, 658),
                    RGB(250, 252, 255), RGB(218, 226, 237), radius);
    if (bufferDc && bufferBitmap) {
        BitBlt(paintDc, paint.rcPaint.left, paint.rcPaint.top,
               paint.rcPaint.right - paint.rcPaint.left,
               paint.rcPaint.bottom - paint.rcPaint.top,
               bufferDc, paint.rcPaint.left, paint.rcPaint.top, SRCCOPY);
        SelectObject(bufferDc, oldBitmap);
        DeleteObject(bufferBitmap);
        DeleteDC(bufferDc);
    }
    EndPaint(window, &paint);
}

HWND CreateSettingsControl(HWND parent, DWORD exStyle, const wchar_t* className,
                           const wchar_t* text, DWORD style,
                           int x, int y, int width, int height, UINT id = 0) {
    HWND control = CreateWindowExW(
        exStyle, className, text, WS_CHILD | WS_VISIBLE | style,
        ScaleForDpi(parent, x), ScaleForDpi(parent, y),
        ScaleForDpi(parent, width), ScaleForDpi(parent, height),
        parent, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_instance, nullptr);
    if (control) {
        SetWindowTheme(control, L"Explorer", nullptr);
        if (g_uiFont) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_uiFont), TRUE);
    }
    return control;
}

void AddComboItems(HWND combo, const std::vector<const wchar_t*>& values) {
    for (const wchar_t* value : values) SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(value));
}

void SetIntegerText(HWND edit, int value) {
    const std::wstring text = std::to_wstring(value);
    SetWindowTextW(edit, text.c_str());
}

void UpdatePeriodControls() {
    for (std::size_t index = 0; index < g_effectCombos.size(); ++index) {
        const int selection = static_cast<int>(SendMessageW(g_effectCombos[index], CB_GETCURSEL, 0, 0));
        EnableWindow(g_periodEdits[index], selection != static_cast<int>(LightEffect::Steady));
    }
}

void PopulateSettingsControls() {
    SendDlgItemMessageW(g_settingsWindow, ControlPosition, CB_SETCURSEL,
                        static_cast<WPARAM>(g_settingsDraft.position), 0);
    SendDlgItemMessageW(g_settingsWindow, ControlMonitor, CB_SETCURSEL,
                        static_cast<WPARAM>(g_settingsDraft.monitorMode), 0);
    SendDlgItemMessageW(g_settingsWindow, ControlShape, CB_SETCURSEL,
                        static_cast<WPARAM>(g_settingsDraft.shape), 0);
    SendDlgItemMessageW(g_settingsWindow, ControlTaskCount, CB_SETCURSEL,
                        static_cast<WPARAM>(g_settingsDraft.taskCount - kMinimumTaskCount), 0);
    SetIntegerText(GetDlgItem(g_settingsWindow, ControlThickness), g_settingsDraft.thickness);
    SetIntegerText(GetDlgItem(g_settingsWindow, ControlLength), g_settingsDraft.lengthPercent);
    SetIntegerText(GetDlgItem(g_settingsWindow, ControlOffset), g_settingsDraft.edgeOffset);
    SetIntegerText(GetDlgItem(g_settingsWindow, ControlAxisOffset), g_settingsDraft.axisOffset);
    SetIntegerText(GetDlgItem(g_settingsWindow, ControlRadius), g_settingsDraft.cornerRadius);
    SetIntegerText(GetDlgItem(g_settingsWindow, ControlBrightness), g_settingsDraft.brightnessPercent);
    SetIntegerText(GetDlgItem(g_settingsWindow, ControlDuration),
                   g_settingsDraft.completedDimDelaySeconds);
    CheckDlgButton(g_settingsWindow, ControlGradient,
                   g_settingsDraft.gradient ? BST_CHECKED : BST_UNCHECKED);

    for (std::size_t index = 0; index < g_settingsDraft.states.size(); ++index) {
        const StateStyle& style = g_settingsDraft.states[index];
        SendMessageW(g_effectCombos[index], CB_SETCURSEL, static_cast<WPARAM>(style.effect), 0);
        SetIntegerText(g_periodEdits[index], style.periodMs);
        InvalidateRect(g_colorButtons[index], nullptr, TRUE);
    }
    SendDlgItemMessageW(g_settingsWindow, ControlPreviewState, CB_SETCURSEL, 0, 0);
    UpdatePeriodControls();
}

void UpdateConnectionUi() {
    g_connectionSnapshot = GetConnectionState();
    if (!g_settingsWindow) return;
    std::wstring status = L"● Codex 状态监听未启动";
    std::wstring detail = L"无法打开 Codex 会话状态目录";
    std::wstring action = L"重试监听";
    if (g_sessionWatcherOnline.load()) {
        if (g_codexVerifiedThisRun) {
            status = L"● Codex 已成功连接";
            detail = L"已收到 " + std::to_wstring(g_realEventCount) + L" 个真实任务事件";
            action = L"检查连接";
        } else {
            status = L"● Codex 状态监听已就绪";
            detail = L"等待下一次真实任务开始或完成事件";
            action = L"检查监听";
        }
    } else {
        switch (g_connectionSnapshot) {
            case ConnectionState::Connected:
                if (g_signalBridgeOnline) {
                    status = L"● 旧版 Hooks 已就绪";
                    detail = L"会话监听异常，当前使用 Hooks 备用通道";
                    action = L"检查连接";
                } else {
                    status = L"● Codex 接收通道异常";
                    detail = L"会话监听与 Hooks 通道均未启动";
                    action = L"重试通道";
                }
                break;
            case ConnectionState::NeedsRepair:
                status = L"● 备用 Hooks 需要修复";
                detail = L"程序位置变化后需要更新旧版连接";
                action = L"一键修复";
                break;
            case ConnectionState::Conflict:
                status = L"● 检测到自定义 Hooks";
                detail = L"会话监听异常；自定义 Hooks 未被覆盖";
                action = L"重试监听";
                break;
            case ConnectionState::Missing:
            default:
                break;
        }
    }
    SetDlgItemTextW(g_settingsWindow, ControlConnectionStatus, status.c_str());
    SetDlgItemTextW(g_settingsWindow, ControlConnectionDetail, detail.c_str());
    SetDlgItemTextW(g_settingsWindow, ControlConnectionAction, action.c_str());
    if (g_heroBrush) DeleteObject(g_heroBrush);
    g_heroBrush = CreateSolidBrush(ConnectionHeroColor());
    RECT hero = LogicalRect(g_settingsWindow, 16, 14, 884, 104);
    InvalidateRect(g_settingsWindow, &hero, FALSE);
    constexpr std::array<UINT, 4> heroLabels{
        ControlAppTitle, ControlAppSubtitle, ControlConnectionStatus, ControlConnectionDetail
    };
    for (UINT id : heroLabels) {
        if (HWND control = GetDlgItem(g_settingsWindow, id)) {
            InvalidateRect(control, nullptr, TRUE);
        }
    }
}

void UpdateDirectEditUi() {
    if (!g_settingsWindow) return;
    SetDlgItemTextW(g_settingsWindow, ControlDirectEdit,
                    g_directEditMode ? L"完成拖动" : L"拖动调整灯条");
    SetDlgItemTextW(g_settingsWindow, ControlEditHint,
        g_directEditMode
            ? L"编辑模式已开启：拖动灯条本体可移动；拖动白色边界或控制点可缩放。"
            : L"“预览”查看动画；“拖动调整灯条”可直接修改位置、长度与厚度。" );
}

void CreateSettingsControls(HWND window) {
    const int dpi = static_cast<int>(GetDpiForWindow(window));
    g_uiFont = CreateFontW(-MulDiv(10, dpi, 72), 0, 0, 0, FW_NORMAL,
                          FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Text");
    g_titleFont = CreateFontW(-MulDiv(20, dpi, 72), 0, 0, 0, FW_SEMIBOLD,
                             FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Display");
    g_sectionFont = CreateFontW(-MulDiv(11, dpi, 72), 0, 0, 0, FW_SEMIBOLD,
                               FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Text");
    g_captionFont = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL,
                               FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                               CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Variable Text");
    g_cardBrush = CreateSolidBrush(RGB(250, 252, 255));
    g_footerBrush = CreateSolidBrush(RGB(236, 240, 246));

    const std::wstring appTitle = std::wstring(L"Codex Task Light  ·  v") + kAppVersion;
    HWND title = CreateSettingsControl(window, 0, L"STATIC", appTitle.c_str(), SS_LEFT,
                                       38, 28, 430, 34, ControlAppTitle);
    SetControlFont(title, g_titleFont);
    HWND subtitle = CreateSettingsControl(window, 0, L"STATIC",
        L"专注工作，任务完成时由灯光把你叫回来。", SS_LEFT,
        40, 68, 470, 22, ControlAppSubtitle);
    SetControlFont(subtitle, g_captionFont);
    HWND connectionStatus = CreateSettingsControl(window, 0, L"STATIC", L"", SS_LEFT,
        565, 31, 210, 26, ControlConnectionStatus);
    SetControlFont(connectionStatus, g_sectionFont);
    HWND connectionDetail = CreateSettingsControl(window, 0, L"STATIC", L"", SS_LEFT,
        565, 61, 210, 22, ControlConnectionDetail);
    SetControlFont(connectionDetail, g_captionFont);
    CreateSettingsControl(window, 0, L"BUTTON", L"检查连接", WS_TABSTOP | BS_PUSHBUTTON,
                          779, 39, 82, 34, ControlConnectionAction);

    HWND appearanceHeading = CreateSettingsControl(window, 0, L"STATIC", L"灯条外观与位置",
        SS_LEFT, 38, 132, 240, 25, ControlAppearanceHeading);
    SetControlFont(appearanceHeading, g_sectionFont);

    constexpr std::array<int, 4> columns{38, 252, 466, 680};
    const auto createFieldLabel = [&](const wchar_t* text, int column, int y) {
        HWND label = CreateSettingsControl(window, 0, L"STATIC", text, SS_LEFT,
            columns[column], y, 178, 20);
        SetControlFont(label, g_captionFont);
    };

    createFieldLabel(L"屏幕位置", 0, 161);
    HWND position = CreateSettingsControl(window, 0, WC_COMBOBOXW, L"",
        WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 38, 180, 178, 180, ControlPosition);
    AddComboItems(position, {L"屏幕顶部", L"屏幕底部", L"屏幕左侧", L"屏幕右侧"});

    createFieldLabel(L"显示范围", 1, 161);
    HWND monitor = CreateSettingsControl(window, 0, WC_COMBOBOXW, L"",
        WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 252, 180, 178, 120, ControlMonitor);
    AddComboItems(monitor, {L"全部显示器", L"仅主显示器"});

    createFieldLabel(L"灯条形状", 2, 161);
    HWND shape = CreateSettingsControl(window, 0, WC_COMBOBOXW, L"",
        WS_TABSTOP | CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL,
        466, 180, 178, 150, ControlShape);
    AddComboItems(shape, {L"矩形灯条", L"圆角灯条", L"胶囊灯条"});
    SendMessageW(shape, CB_SETITEMHEIGHT, 0, ScaleForDpi(window, 28));
    SendMessageW(shape, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), ScaleForDpi(window, 25));

    createFieldLabel(L"表面质感", 3, 161);
    CreateSettingsControl(window, 0, L"BUTTON", L"柔和渐变",
        WS_TABSTOP | BS_AUTOCHECKBOX, 680, 180, 178, 30, ControlGradient);

    createFieldLabel(L"厚度（2–160 px）", 0, 220);
    HWND thickness = CreateSettingsControl(window, WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, 38, 239, 178, 30, ControlThickness);
    SendMessageW(thickness, EM_SETLIMITTEXT, 3, 0);

    createFieldLabel(L"长度（5–100%）", 1, 220);
    HWND length = CreateSettingsControl(window, WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, 252, 239, 178, 30, ControlLength);
    SendMessageW(length, EM_SETLIMITTEXT, 3, 0);

    createFieldLabel(L"距离屏幕边缘（px）", 2, 220);
    HWND offset = CreateSettingsControl(window, WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, 466, 239, 178, 30, ControlOffset);
    SendMessageW(offset, EM_SETLIMITTEXT, 4, 0);

    createFieldLabel(L"沿屏幕边缘偏移（px）", 3, 220);
    HWND axisOffset = CreateSettingsControl(window, WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_TABSTOP | ES_RIGHT | ES_AUTOHSCROLL, 680, 239, 178, 30, ControlAxisOffset);
    SendMessageW(axisOffset, EM_SETLIMITTEXT, 5, 0);

    createFieldLabel(L"圆角半径（0–80 px）", 0, 279);
    HWND radius = CreateSettingsControl(window, WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, 38, 298, 178, 30, ControlRadius);
    SendMessageW(radius, EM_SETLIMITTEXT, 2, 0);

    createFieldLabel(L"最高亮度（10–100%）", 1, 279);
    HWND brightness = CreateSettingsControl(window, WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, 252, 298, 178, 30, ControlBrightness);
    SendMessageW(brightness, EM_SETLIMITTEXT, 3, 0);

    createFieldLabel(L"完成后降亮（秒，0=不降）", 2, 279);
    HWND duration = CreateSettingsControl(window, WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL, 466, 298, 178, 30, ControlDuration);
    SendMessageW(duration, EM_SETLIMITTEXT, 5, 0);

    createFieldLabel(L"同时显示的任务数量", 3, 279);
    HWND taskCount = CreateSettingsControl(window, 0, WC_COMBOBOXW, L"",
        WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        680, 298, 178, 220, ControlTaskCount);
    for (int count = kMinimumTaskCount; count <= kMaximumTaskCount; ++count) {
        const std::wstring label = std::to_wstring(count) + L" 个任务";
        SendMessageW(taskCount, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
    }

    HWND stylesHeading = CreateSettingsControl(window, 0, L"STATIC", L"任务状态灯光",
        SS_LEFT, 38, 384, 220, 25, ControlStylesHeading);
    SetControlFont(stylesHeading, g_sectionFont);
    CreateSettingsControl(window, 0, L"STATIC", L"状态", SS_LEFT, 40, 413, 90, 20);
    CreateSettingsControl(window, 0, L"STATIC", L"颜色", SS_LEFT, 150, 413, 170, 20);
    CreateSettingsControl(window, 0, L"STATIC", L"灯光效果", SS_LEFT, 340, 413, 140, 20);
    CreateSettingsControl(window, 0, L"STATIC", L"动画周期（毫秒）", SS_LEFT, 560, 413, 145, 20);

    constexpr std::array<const wchar_t*, 4> stateLabels{
        L"正在运行", L"等待操作", L"任务完成", L"任务异常"
    };
    for (std::size_t index = 0; index < stateLabels.size(); ++index) {
        const int y = 436 + static_cast<int>(index) * 31;
        CreateSettingsControl(window, 0, L"STATIC", stateLabels[index], SS_LEFT,
                              40, y + 5, 90, 22);
        g_colorButtons[index] = CreateSettingsControl(
            window, 0, L"BUTTON", L"", WS_TABSTOP | BS_OWNERDRAW,
            150, y, 154, 27, ControlColorBase + static_cast<UINT>(index));
        g_effectCombos[index] = CreateSettingsControl(
            window, 0, WC_COMBOBOXW, L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
            340, y, 166, 120, ControlEffectBase + static_cast<UINT>(index));
        AddComboItems(g_effectCombos[index], {L"常亮", L"呼吸", L"闪烁"});
        g_periodEdits[index] = CreateSettingsControl(
            window, WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_TABSTOP | ES_NUMBER | ES_RIGHT | ES_AUTOHSCROLL,
            560, y, 138, 27, ControlPeriodBase + static_cast<UINT>(index));
        SendMessageW(g_periodEdits[index], EM_SETLIMITTEXT, 5, 0);
        HWND range = CreateSettingsControl(window, 0, L"STATIC", L"100–10000", SS_LEFT,
                                           714, y + 5, 120, 22);
        SetControlFont(range, g_captionFont);
    }

    HWND previewHeading = CreateSettingsControl(window, 0, L"STATIC", L"实时预览与直接调整",
        SS_LEFT, 38, 594, 210, 25, ControlPreviewHeading);
    SetControlFont(previewHeading, g_sectionFont);
    HWND previewState = CreateSettingsControl(window, 0, WC_COMBOBOXW, L"",
        WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        242, 590, 150, 150, ControlPreviewState);
    AddComboItems(previewState, {L"正在运行", L"等待操作", L"任务完成", L"任务异常"});
    CreateSettingsControl(window, 0, L"BUTTON", L"预览动画",
        WS_TABSTOP | BS_PUSHBUTTON, 404, 588, 112, 32, ControlPreview);
    CreateSettingsControl(window, 0, L"BUTTON", L"拖动调整灯条",
        WS_TABSTOP | BS_PUSHBUTTON, 526, 588, 142, 32, ControlDirectEdit);
    CreateSettingsControl(window, 0, L"BUTTON", L"停止预览",
        WS_TABSTOP | BS_PUSHBUTTON, 678, 588, 110, 32, ControlStopPreview);
    HWND editHint = CreateSettingsControl(window, 0, L"STATIC", L"", SS_LEFT,
        38, 628, 810, 20, ControlEditHint);
    SetControlFont(editHint, g_captionFont);

    const std::wstring configLabel = L"便携配置：" + GetSettingsPath();
    HWND config = CreateSettingsControl(window, 0, L"STATIC", configLabel.c_str(),
        SS_LEFT | SS_PATHELLIPSIS, 20, 670, 620, 22, ControlConfigPath);
    SetControlFont(config, g_captionFont);
    CreateSettingsControl(window, 0, L"BUTTON", L"恢复默认",
        WS_TABSTOP | BS_PUSHBUTTON, 20, 704, 112, 34, ControlDefaults);
    CreateSettingsControl(window, 0, L"BUTTON", L"取消",
        WS_TABSTOP | BS_PUSHBUTTON, 650, 704, 104, 34, ControlCancel);
    CreateSettingsControl(window, 0, L"BUTTON", L"保存并应用",
        WS_TABSTOP | BS_DEFPUSHBUTTON, 766, 704, 116, 34, ControlSave);

    PopulateSettingsControls();
    UpdateConnectionUi();
    UpdateDirectEditUi();
}

bool ReadIntegerControl(HWND window, UINT id, int minimum, int maximum,
                        const wchar_t* label, int& result) {
    wchar_t text[32]{};
    GetDlgItemTextW(window, id, text, static_cast<int>(std::size(text)));
    wchar_t* end = nullptr;
    const long value = wcstol(text, &end, 10);
    if (end == text || *end != L'\0' || value < minimum || value > maximum) {
        std::wstring message = L"“" + std::wstring(label) + L"”请输入 " +
                               std::to_wstring(minimum) + L"–" +
                               std::to_wstring(maximum) + L" 之间的整数。";
        MessageBoxW(window, message.c_str(), kAppName, MB_OK | MB_ICONWARNING);
        HWND edit = GetDlgItem(window, id);
        SetFocus(edit);
        SendMessageW(edit, EM_SETSEL, 0, -1);
        return false;
    }
    result = static_cast<int>(value);
    return true;
}

int ComboSelection(HWND window, UINT id, int fallback) {
    const LRESULT selection = SendDlgItemMessageW(window, id, CB_GETCURSEL, 0, 0);
    return selection == CB_ERR ? fallback : static_cast<int>(selection);
}

bool ReadSettingsControls(AppSettings& output) {
    AppSettings settings = g_settingsDraft;
    settings.position = static_cast<BarPosition>(ComboSelection(
        g_settingsWindow, ControlPosition, static_cast<int>(settings.position)));
    settings.monitorMode = static_cast<MonitorMode>(ComboSelection(
        g_settingsWindow, ControlMonitor, static_cast<int>(settings.monitorMode)));
    settings.shape = static_cast<BarShape>(ComboSelection(
        g_settingsWindow, ControlShape, static_cast<int>(settings.shape)));
    settings.taskCount = ComboSelection(
        g_settingsWindow, ControlTaskCount, settings.taskCount - kMinimumTaskCount) +
        kMinimumTaskCount;

    if (!ReadIntegerControl(g_settingsWindow, ControlThickness, 2, 160,
                            L"灯条厚度", settings.thickness) ||
        !ReadIntegerControl(g_settingsWindow, ControlLength, 5, 100,
                            L"灯条长度", settings.lengthPercent) ||
        !ReadIntegerControl(g_settingsWindow, ControlOffset, 0, 1000,
                            L"边缘距离", settings.edgeOffset) ||
        !ReadIntegerControl(g_settingsWindow, ControlAxisOffset, -4000, 4000,
                            L"沿边缘偏移", settings.axisOffset) ||
        !ReadIntegerControl(g_settingsWindow, ControlRadius, 0, 80,
                            L"圆角", settings.cornerRadius) ||
        !ReadIntegerControl(g_settingsWindow, ControlBrightness, 10, 100,
                            L"最高亮度", settings.brightnessPercent) ||
        !ReadIntegerControl(g_settingsWindow, ControlDuration, 0, 86400,
                            L"完成后降亮时间", settings.completedDimDelaySeconds)) {
        return false;
    }
    settings.gradient = IsDlgButtonChecked(g_settingsWindow, ControlGradient) == BST_CHECKED;

    constexpr std::array<const wchar_t*, 4> periodLabels{
        L"运行状态动画周期", L"等待状态动画周期", L"完成状态动画周期", L"异常状态动画周期"
    };
    for (std::size_t index = 0; index < settings.states.size(); ++index) {
        settings.states[index].effect = static_cast<LightEffect>(SendMessageW(
            g_effectCombos[index], CB_GETCURSEL, 0, 0));
        if (!ReadIntegerControl(g_settingsWindow,
                                ControlPeriodBase + static_cast<UINT>(index),
                                100, 10000, periodLabels[index], settings.states[index].periodMs)) {
            return false;
        }
    }
    NormalizeSettings(settings);
    output = settings;
    return true;
}

SignalKind SelectedPreviewState() {
    switch (ComboSelection(g_settingsWindow, ControlPreviewState, 0)) {
        case 1: return SignalKind::NeedsInput;
        case 2: return SignalKind::Completed;
        case 3: return SignalKind::Failed;
        default: return SignalKind::Running;
    }
}

void RebuildLight() {
    RecreateOverlays();
    RefreshDisplay();
}

void StartSettingsPreview() {
    AppSettings draft{};
    if (!ReadSettingsControls(draft)) return;
    g_settingsDraft = draft;
    g_settings = draft;
    g_previewState = SelectedPreviewState();
    g_previewActive = true;
    RebuildLight();
}

void ToggleDirectEditMode() {
    if (!g_directEditMode) {
        AppSettings draft{};
        if (!ReadSettingsControls(draft)) return;
        g_settingsDraft = draft;
        g_settings = draft;
        g_previewState = SelectedPreviewState();
        g_previewActive = true;
        g_directEditMode = true;
    } else {
        g_directEditMode = false;
    }
    RebuildLight();
    UpdateDirectEditUi();
}

void StopSettingsPreview() {
    g_directEditMode = false;
    g_previewActive = false;
    g_settings = g_settingsBeforeDialog;
    RebuildLight();
    UpdateDirectEditUi();
}

void CancelSettingsWindow() {
    g_directEditMode = false;
    g_previewActive = false;
    g_settings = g_settingsBeforeDialog;
    g_keepSettingsOnClose = true;
    RebuildLight();
    DestroyWindow(g_settingsWindow);
}

void SaveSettingsWindow() {
    AppSettings draft{};
    if (!ReadSettingsControls(draft)) return;
    if (!SaveSettings(draft)) {
        MessageBoxW(g_settingsWindow,
            L"无法保存 CodexTaskLight.ini。请把程序放到你有写入权限的文件夹后重试。",
            kAppName, MB_OK | MB_ICONERROR);
        return;
    }
    g_settingsDraft = draft;
    g_settings = draft;
    ReconcileSessionSlotsToTaskCount();
    g_directEditMode = false;
    g_previewActive = false;
    g_keepSettingsOnClose = true;
    RebuildLight();
    DestroyWindow(g_settingsWindow);
}

void ChooseAdvancedStateColor(std::size_t index) {
    CHOOSECOLORW chooser{};
    chooser.lStructSize = sizeof(chooser);
    chooser.hwndOwner = g_settingsWindow;
    chooser.rgbResult = g_settingsDraft.states[index].color;
    chooser.lpCustColors = g_customColors.data();
    chooser.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&chooser)) {
        g_settingsDraft.states[index].color = chooser.rgbResult;
        InvalidateRect(g_colorButtons[index], nullptr, TRUE);
        if (g_previewActive) {
            g_settings.states[index].color = chooser.rgbResult;
            RefreshDisplay();
        }
    }
}

void ApplyPaletteColor(std::size_t colorIndex) {
    if (g_paletteStateIndex >= g_settingsDraft.states.size() ||
        colorIndex >= kPaletteColors.size()) return;
    const COLORREF color = kPaletteColors[colorIndex];
    g_settingsDraft.states[g_paletteStateIndex].color = color;
    InvalidateRect(g_colorButtons[g_paletteStateIndex], nullptr, TRUE);
    if (g_previewActive) {
        g_settings.states[g_paletteStateIndex].color = color;
        RefreshDisplay();
    }
}

void DrawPaletteSwatch(const DRAWITEMSTRUCT& item) {
    if (item.CtlID < PaletteColorBase ||
        item.CtlID >= PaletteColorBase + kPaletteColors.size()) return;
    const std::size_t index = item.CtlID - PaletteColorBase;
    const COLORREF color = kPaletteColors[index];
    RECT rect = item.rcItem;
    InflateRect(&rect, -3, -3);
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color == RGB(245, 245, 247)
                                       ? RGB(190, 195, 205) : ScaleColor(color, 0.82));
    HGDIOBJ oldBrush = SelectObject(item.hDC, brush);
    HGDIOBJ oldPen = SelectObject(item.hDC, pen);
    RoundRect(item.hDC, rect.left, rect.top, rect.right, rect.bottom, 12, 12);
    SelectObject(item.hDC, oldPen);
    SelectObject(item.hDC, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);

    if (g_settingsDraft.states[g_paletteStateIndex].color == color) {
        InflateRect(&rect, 3, 3);
        HPEN selection = CreatePen(PS_SOLID, 2, RGB(25, 96, 210));
        oldPen = SelectObject(item.hDC, selection);
        oldBrush = SelectObject(item.hDC, GetStockObject(NULL_BRUSH));
        RoundRect(item.hDC, rect.left, rect.top, rect.right, rect.bottom, 14, 14);
        SelectObject(item.hDC, oldBrush);
        SelectObject(item.hDC, oldPen);
        DeleteObject(selection);
    }
}

void PaintPaletteSurface(HWND window) {
    PAINTSTRUCT paint{};
    HDC dc = BeginPaint(window, &paint);
    RECT client{};
    GetClientRect(window, &client);
    HBRUSH background = CreateSolidBrush(RGB(247, 249, 253));
    FillRect(dc, &client, background);
    DeleteObject(background);
    DrawRoundedCard(dc, LogicalRect(window, 8, 8, 382, 222),
                    RGB(252, 253, 255), RGB(213, 222, 234), ScaleForDpi(window, 14));
    EndPaint(window, &paint);
}

void CreatePaletteControls(HWND window) {
    HWND title = CreateSettingsControl(window, 0, L"STATIC", L"选择灯光颜色", SS_LEFT,
                                       22, 20, 210, 25);
    SetControlFont(title, g_sectionFont);
    for (std::size_t index = 0; index < kPaletteColors.size(); ++index) {
        const int column = static_cast<int>(index % 8);
        const int row = static_cast<int>(index / 8);
        CreateSettingsControl(window, 0, L"BUTTON", L"",
            WS_TABSTOP | BS_OWNERDRAW, 20 + column * 44, 52 + row * 43,
            36, 34, PaletteColorBase + static_cast<UINT>(index));
    }
    CreateSettingsControl(window, 0, L"BUTTON", L"更多颜色…",
        WS_TABSTOP | BS_PUSHBUTTON, 238, 184, 124, 28, PaletteMoreColors);
    HWND hint = CreateSettingsControl(window, 0, L"STATIC", L"24 个常用色",
                                      SS_LEFT, 22, 190, 150, 22);
    SetControlFont(hint, g_captionFont);
}

LRESULT CALLBACK PaletteWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            g_paletteWindow = window;
            ApplyModernWindowEffects(window, true);
            CreatePaletteControls(window);
            return 0;
        case WM_PAINT:
            PaintPaletteSurface(window);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, RGB(250, 252, 255));
            SetTextColor(dc, RGB(55, 62, 76));
            return reinterpret_cast<LRESULT>(g_cardBrush ? g_cardBrush : GetSysColorBrush(COLOR_WINDOW));
        }
        case WM_DRAWITEM:
            if (lParam) DrawPaletteSwatch(*reinterpret_cast<DRAWITEMSTRUCT*>(lParam));
            return TRUE;
        case WM_COMMAND: {
            const UINT id = LOWORD(wParam);
            if (id >= PaletteColorBase && id < PaletteColorBase + kPaletteColors.size()) {
                ApplyPaletteColor(id - PaletteColorBase);
                DestroyWindow(window);
                return 0;
            }
            if (id == PaletteMoreColors) {
                const std::size_t stateIndex = g_paletteStateIndex;
                DestroyWindow(window);
                ChooseAdvancedStateColor(stateIndex);
                return 0;
            }
            break;
        }
        case WM_ACTIVATE:
            if (LOWORD(wParam) == WA_INACTIVE) PostMessageW(window, WM_CLOSE, 0, 0);
            return 0;
        case WM_KEYDOWN:
            if (wParam == VK_ESCAPE) DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            if (g_paletteWindow == window) g_paletteWindow = nullptr;
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void ShowColorPalette(std::size_t index) {
    if (index >= g_colorButtons.size()) return;
    if (g_paletteWindow) DestroyWindow(g_paletteWindow);
    g_paletteStateIndex = index;
    RECT anchor{};
    GetWindowRect(g_colorButtons[index], &anchor);
    const int width = ScaleForDpi(g_settingsWindow, 390);
    const int height = ScaleForDpi(g_settingsWindow, 230);
    RECT work{};
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(MonitorFromRect(&anchor, MONITOR_DEFAULTTONEAREST), &info)) {
        work = info.rcWork;
    }
    int x = anchor.left;
    int y = anchor.bottom + ScaleForDpi(g_settingsWindow, 6);
    if (x + width > work.right) x = work.right - width;
    if (y + height > work.bottom) y = anchor.top - height - ScaleForDpi(g_settingsWindow, 6);
    HWND palette = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_TOPMOST, kPaletteClass, L"灯光调色盘", WS_POPUP,
        x, y, width, height, g_settingsWindow, nullptr, g_instance, nullptr);
    if (palette) {
        ShowWindow(palette, SW_SHOWNORMAL);
        UpdateWindow(palette);
    }
}

void DrawColorButton(const DRAWITEMSTRUCT& item) {
    const UINT id = item.CtlID;
    if (id < ControlColorBase || id >= ControlColorBase + g_settingsDraft.states.size()) return;
    const std::size_t index = id - ControlColorBase;
    const COLORREF color = g_settingsDraft.states[index].color;
    RECT rect = item.rcItem;
    InflateRect(&rect, -1, -1);
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, ScaleColor(color, 0.75));
    HGDIOBJ oldBrush = SelectObject(item.hDC, brush);
    HGDIOBJ oldPen = SelectObject(item.hDC, pen);
    RoundRect(item.hDC, rect.left, rect.top, rect.right, rect.bottom, 12, 12);
    SelectObject(item.hDC, oldPen);
    SelectObject(item.hDC, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);

    wchar_t label[16]{};
    swprintf_s(label, L"#%02X%02X%02X  ▾", GetRValue(color), GetGValue(color), GetBValue(color));
    const int luminance = GetRValue(color) * 299 + GetGValue(color) * 587 + GetBValue(color) * 114;
    SetTextColor(item.hDC, luminance > 145000 ? RGB(20, 20, 20) : RGB(255, 255, 255));
    SetBkMode(item.hDC, TRANSPARENT);
    DrawTextW(item.hDC, label, -1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    if (item.itemState & ODS_FOCUS) {
        InflateRect(&rect, -3, -3);
        DrawFocusRect(item.hDC, &rect);
    }
}

void DrawShapeComboItem(const DRAWITEMSTRUCT& item) {
    if (item.CtlID != ControlShape || item.itemID == static_cast<UINT>(-1)) return;
    const bool selected = (item.itemState & ODS_SELECTED) != 0;
    const bool disabled = (item.itemState & ODS_DISABLED) != 0;
    const COLORREF backgroundColor = selected ? GetSysColor(COLOR_HIGHLIGHT)
                                              : GetSysColor(COLOR_WINDOW);
    const COLORREF textColor = disabled ? GetSysColor(COLOR_GRAYTEXT)
        : (selected ? GetSysColor(COLOR_HIGHLIGHTTEXT) : GetSysColor(COLOR_WINDOWTEXT));
    HBRUSH background = CreateSolidBrush(backgroundColor);
    FillRect(item.hDC, &item.rcItem, background);
    DeleteObject(background);

    std::array<wchar_t, 64> label{};
    SendMessageW(item.hwndItem, CB_GETLBTEXT, item.itemID,
                 reinterpret_cast<LPARAM>(label.data()));
    RECT textRect = item.rcItem;
    textRect.left += ScaleForDpi(g_settingsWindow, 8);
    textRect.right -= ScaleForDpi(g_settingsWindow, 58);
    SetBkMode(item.hDC, TRANSPARENT);
    SetTextColor(item.hDC, textColor);
    HFONT oldFont = g_uiFont
        ? reinterpret_cast<HFONT>(SelectObject(item.hDC, g_uiFont)) : nullptr;
    DrawTextW(item.hDC, label.data(), -1, &textRect,
              DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    if (oldFont) SelectObject(item.hDC, oldFont);

    RECT thumbnail = item.rcItem;
    thumbnail.right -= ScaleForDpi(g_settingsWindow, 9);
    thumbnail.left = thumbnail.right - ScaleForDpi(g_settingsWindow, 42);
    const int previewHeight = ScaleForDpi(g_settingsWindow, 10);
    const int centerY = (thumbnail.top + thumbnail.bottom) / 2;
    thumbnail.top = centerY - previewHeight / 2;
    thumbnail.bottom = thumbnail.top + previewHeight;
    const COLORREF previewColor = disabled ? RGB(158, 164, 176)
                                           : (selected ? RGB(225, 240, 255) : RGB(25, 132, 255));
    HBRUSH previewBrush = CreateSolidBrush(previewColor);
    HPEN previewPen = CreatePen(PS_SOLID, 1, ScaleColor(previewColor, 0.72));
    HGDIOBJ oldBrush = SelectObject(item.hDC, previewBrush);
    HGDIOBJ oldPen = SelectObject(item.hDC, previewPen);
    const BarShape shape = static_cast<BarShape>(std::clamp<UINT>(item.itemID, 0, 2));
    if (shape == BarShape::Rectangle) {
        Rectangle(item.hDC, thumbnail.left, thumbnail.top, thumbnail.right, thumbnail.bottom);
    } else {
        const int diameter = shape == BarShape::Capsule
            ? previewHeight : ScaleForDpi(g_settingsWindow, 5);
        RoundRect(item.hDC, thumbnail.left, thumbnail.top, thumbnail.right, thumbnail.bottom,
                  diameter, diameter);
    }
    SelectObject(item.hDC, oldPen);
    SelectObject(item.hDC, oldBrush);
    DeleteObject(previewPen);
    DeleteObject(previewBrush);

    if (item.itemState & ODS_FOCUS) {
        RECT focus = item.rcItem;
        InflateRect(&focus, -2, -2);
        DrawFocusRect(item.hDC, &focus);
    }
}

void HandleConnectionAction() {
    if (!g_sessionWatcherOnline.load()) StartSessionWatcher();
    std::wstring message;
    UINT icon = MB_ICONINFORMATION;
    if (g_sessionWatcherOnline.load() && g_codexVerifiedThisRun) {
        message = L"Codex 连接已通过真实任务事件验证。\n\n"
                  L"任务开始会显示蓝灯，任务完成会显示绿灯。";
    } else if (g_sessionWatcherOnline.load()) {
        message = L"Codex 状态监听已就绪。\n\n"
                  L"不需要新建任务，也不依赖 Hooks；下一次任务开始或完成时会自动验证。";
    } else {
        message = L"无法启动 Codex 会话状态监听。\n\n"
                  L"请确认当前 Windows 用户已经运行过 Codex，然后重新打开本软件。";
        icon = MB_ICONERROR;
    }
    MessageBoxW(g_settingsWindow, message.c_str(), kAppName, MB_OK | icon);
    WriteRuntimeStatus();
    UpdateConnectionUi();
}

LRESULT CALLBACK SettingsWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            g_settingsWindow = window;
            ApplyModernWindowEffects(window, false);
            CreateSettingsControls(window);
            return 0;
        case WM_PAINT:
            PaintSettingsSurface(window);
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_CTLCOLORSTATIC: {
            HDC dc = reinterpret_cast<HDC>(wParam);
            const HWND control = reinterpret_cast<HWND>(lParam);
            const int id = GetDlgCtrlID(control);
            HBRUSH background = g_cardBrush;
            COLORREF backgroundColor = RGB(250, 252, 255);
            if (id == ControlAppTitle || id == ControlAppSubtitle ||
                id == ControlConnectionStatus || id == ControlConnectionDetail) {
                background = g_heroBrush;
                backgroundColor = ConnectionHeroColor();
            } else if (id == ControlConfigPath) {
                background = g_footerBrush;
                backgroundColor = RGB(236, 240, 246);
            }
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, backgroundColor);
            COLORREF textColor = RGB(42, 49, 62);
            if (id == ControlConnectionStatus) {
                textColor = g_codexVerifiedThisRun
                    ? RGB(20, 132, 78) : RGB(190, 112, 16);
            } else if (id == ControlAppSubtitle || id == ControlConnectionDetail ||
                       id == ControlEditHint || id == ControlConfigPath) {
                textColor = RGB(91, 101, 119);
            }
            SetTextColor(dc, textColor);
            return reinterpret_cast<LRESULT>(background ? background : GetSysColorBrush(COLOR_WINDOW));
        }
        case WM_CTLCOLORBTN: {
            HDC dc = reinterpret_cast<HDC>(wParam);
            SetBkMode(dc, OPAQUE);
            SetBkColor(dc, RGB(250, 252, 255));
            return reinterpret_cast<LRESULT>(g_cardBrush ? g_cardBrush : GetSysColorBrush(COLOR_WINDOW));
        }
        case WM_COMMAND: {
            const UINT id = LOWORD(wParam);
            const UINT notification = HIWORD(wParam);
            if (id >= ControlColorBase && id < ControlColorBase + g_colorButtons.size() &&
                notification == BN_CLICKED) {
                ShowColorPalette(id - ControlColorBase);
                return 0;
            }
            if (id >= ControlEffectBase && id < ControlEffectBase + g_effectCombos.size() &&
                notification == CBN_SELCHANGE) {
                UpdatePeriodControls();
                return 0;
            }
            switch (id) {
                case ControlConnectionAction: HandleConnectionAction(); return 0;
                case ControlPreview: StartSettingsPreview(); return 0;
                case ControlDirectEdit: ToggleDirectEditMode(); return 0;
                case ControlStopPreview: StopSettingsPreview(); return 0;
                case ControlDefaults: {
                    const bool wasPreviewing = g_previewActive;
                    g_settingsDraft = DefaultSettings();
                    PopulateSettingsControls();
                    if (wasPreviewing) StartSettingsPreview();
                    return 0;
                }
                case ControlSave: SaveSettingsWindow(); return 0;
                case ControlCancel: CancelSettingsWindow(); return 0;
                default: break;
            }
            break;
        }
        case WM_DRAWITEM:
            if (lParam) {
                const auto& item = *reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
                if (item.CtlID == ControlShape) DrawShapeComboItem(item);
                else DrawColorButton(item);
            }
            return TRUE;
        case WM_CLOSE:
            CancelSettingsWindow();
            return 0;
        case WM_DESTROY:
            if (g_paletteWindow) DestroyWindow(g_paletteWindow);
            if (!g_keepSettingsOnClose) {
                g_directEditMode = false;
                g_previewActive = false;
                g_settings = g_settingsBeforeDialog;
                RebuildLight();
            }
            if (g_uiFont) {
                DeleteObject(g_uiFont);
                g_uiFont = nullptr;
            }
            if (g_titleFont) {
                DeleteObject(g_titleFont);
                g_titleFont = nullptr;
            }
            if (g_sectionFont) {
                DeleteObject(g_sectionFont);
                g_sectionFont = nullptr;
            }
            if (g_captionFont) {
                DeleteObject(g_captionFont);
                g_captionFont = nullptr;
            }
            if (g_cardBrush) {
                DeleteObject(g_cardBrush);
                g_cardBrush = nullptr;
            }
            if (g_heroBrush) {
                DeleteObject(g_heroBrush);
                g_heroBrush = nullptr;
            }
            if (g_footerBrush) {
                DeleteObject(g_footerBrush);
                g_footerBrush = nullptr;
            }
            g_colorButtons.fill(nullptr);
            g_effectCombos.fill(nullptr);
            g_periodEdits.fill(nullptr);
            g_settingsWindow = nullptr;
            g_keepSettingsOnClose = false;
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

void ShowSettingsWindow() {
    if (g_settingsWindow) {
        ShowWindow(g_settingsWindow, SW_RESTORE);
        SetForegroundWindow(g_settingsWindow);
        return;
    }

    g_settingsBeforeDialog = g_settings;
    g_settingsDraft = g_settings;
    g_previewActive = false;
    g_directEditMode = false;
    g_keepSettingsOnClose = false;

    RECT workArea{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    const int width = ScaleForDpi(nullptr, 920);
    const int height = ScaleForDpi(nullptr, 790);
    const int x = static_cast<int>(workArea.left) +
                  std::max(0, (static_cast<int>(workArea.right - workArea.left) - width) / 2);
    const int y = static_cast<int>(workArea.top) +
                  std::max(0, (static_cast<int>(workArea.bottom - workArea.top) - height) / 2);
    const std::wstring windowTitle = std::wstring(L"Codex Task Light v") +
                                     kAppVersion + L" — 灯光设置";
    HWND window = CreateWindowExW(
        WS_EX_APPWINDOW | WS_EX_CONTROLPARENT, kSettingsClass,
        windowTitle.c_str(),
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN,
        x, y, width, height, nullptr, nullptr, g_instance, nullptr);
    if (window) {
        ShowWindow(window, SW_SHOWNORMAL);
        UpdateWindow(window);
        SetForegroundWindow(window);
    } else {
        const DWORD error = GetLastError();
        const std::wstring message = L"无法创建设置窗口，Windows 错误码：" +
                                     std::to_wstring(error);
        MessageBoxW(g_controller, message.c_str(), kAppName, MB_OK | MB_ICONERROR);
    }
}

void ShowTrayMenu() {
    POINT cursor{};
    GetCursorPos(&cursor);
    HMENU menu = CreatePopupMenu();
    const std::wstring status = L"状态：" + StateLabel(g_displayState);
    AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, status.c_str());
    const std::size_t slotCount = ActiveSessionSlotCount();
    for (std::size_t index = 0; index < slotCount; ++index) {
        const SessionSlot& slot = g_sessionSlots[index];
        std::wstring label = L"槽 " + std::to_wstring(index + 1) + L"：";
        if (!slot.occupied || slot.state == SignalKind::Idle) {
            label += slot.occupied ? SessionDisplayName(slot) + L" — 空闲" : L"空闲";
        } else {
            label += SessionDisplayName(slot);
            label += L" — " + StateLabel(slot.state);
        }
        AppendMenuW(menu, MF_STRING | MF_DISABLED, 0, label.c_str());
    }
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, MenuSettings, L"灯光设置...");
    AppendMenuW(menu, MF_STRING, MenuAcknowledge, L"确认并清除提示");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, MenuTestRunning, L"测试：蓝色运行");
    AppendMenuW(menu, MF_STRING, MenuTestNeedsInput, L"测试：橙色等待");
    AppendMenuW(menu, MF_STRING, MenuTestCompleted, L"测试：绿色完成");
    AppendMenuW(menu, MF_STRING, MenuTestFailed, L"测试：红色错误");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, MenuInstallHooks,
                g_sessionWatcherOnline.load() ? L"检查 Codex 连接（监听已就绪）"
                                              : L"重试 Codex 监听");
    AppendMenuW(menu, MF_STRING, MenuUninstallHooks, L"停用旧版 Hooks 备用连接");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, MenuExit, L"退出");

    SetForegroundWindow(g_controller);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN,
                   cursor.x, cursor.y, 0, g_controller, nullptr);
    DestroyMenu(menu);
}

void HandleMenu(UINT command) {
    switch (command) {
        case MenuAcknowledge: AcknowledgeAttention(); break;
        case MenuSettings: ShowSettingsWindow(); break;
        case MenuTestRunning: ApplySignal(TestPacket(SignalKind::Running)); break;
        case MenuTestNeedsInput: ApplySignal(TestPacket(SignalKind::NeedsInput)); break;
        case MenuTestCompleted: ApplySignal(TestPacket(SignalKind::Completed)); break;
        case MenuTestFailed: ApplySignal(TestPacket(SignalKind::Failed)); break;
        case MenuInstallHooks: HandleConnectionAction(); break;
        case MenuUninstallHooks: UninstallHooks(true); break;
        case MenuExit: DestroyWindow(g_controller); break;
        default: break;
    }
}

LRESULT CALLBACK ControllerWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == g_taskbarCreated && g_taskbarCreated != 0) {
        AddTrayIcon();
        UpdateTrayTooltip();
        return 0;
    }
    switch (message) {
        case WM_CREATE:
            g_controller = window;
            AddTrayIcon();
            RecreateOverlays();
            return 0;
        case WM_COPYDATA: {
            const auto* data = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
            if (data && data->dwData == kPacketTag && data->cbData == sizeof(SignalPacket) && data->lpData) {
                const auto* packet = static_cast<const SignalPacket*>(data->lpData);
                if (IsValidSignalPacket(*packet)) ApplySignal(*packet);
                return TRUE;
            }
            return FALSE;
        }
        case kPipeSignalMessage: {
            const auto* packet = reinterpret_cast<const SignalPacket*>(lParam);
            if (packet && IsValidSignalPacket(*packet)) ApplySignal(*packet);
            return 0;
        }
        case kWatcherStateMessage:
            WriteRuntimeStatus();
            UpdateConnectionUi();
            return 0;
        case kShowSettingsMessage:
            ShowSettingsWindow();
            return 0;
        case kExitMessage:
            DestroyWindow(window);
            return 0;
        case kGeometryChangedMessage:
            RebuildLight();
            if (g_settingsWindow) {
                SetIntegerText(GetDlgItem(g_settingsWindow, ControlThickness), g_settingsDraft.thickness);
                SetIntegerText(GetDlgItem(g_settingsWindow, ControlLength), g_settingsDraft.lengthPercent);
                SetIntegerText(GetDlgItem(g_settingsWindow, ControlOffset), g_settingsDraft.edgeOffset);
                SetIntegerText(GetDlgItem(g_settingsWindow, ControlAxisOffset), g_settingsDraft.axisOffset);
            }
            return 0;
        case WM_TIMER:
            if (wParam == kAnimationTimer) UpdateAnimation();
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_SETTINGCHANGE:
            RecreateOverlays();
            return 0;
        case kTrayMessage:
            switch (LOWORD(lParam)) {
                case WM_CONTEXTMENU:
                case WM_RBUTTONUP:
                    ShowTrayMenu();
                    break;
                case WM_LBUTTONDBLCLK:
                    ShowSettingsWindow();
                    break;
                default:
                    break;
            }
            return 0;
        case WM_COMMAND:
            HandleMenu(LOWORD(wParam));
            return 0;
        case WM_DESTROY:
            StopSessionWatcher();
            StopSignalPipeServer();
            KillTimer(window, kAnimationTimer);
            Shell_NotifyIconW(NIM_DELETE, &g_tray);
            if (g_settingsWindow) {
                g_keepSettingsOnClose = true;
                DestroyWindow(g_settingsWindow);
            }
            for (HWND overlay : g_overlays) DestroyWindow(overlay);
            g_overlays.clear();
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

bool RegisterWindowClasses() {
    HICON largeIcon = LoadApplicationIcon(GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    HICON smallIcon = LoadApplicationIcon(GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));

    WNDCLASSEXW controller{};
    controller.cbSize = sizeof(controller);
    controller.lpfnWndProc = ControllerWindowProc;
    controller.hInstance = g_instance;
    controller.hIcon = largeIcon;
    controller.hIconSm = smallIcon;
    controller.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    controller.lpszClassName = kControllerClass;
    if (!RegisterClassExW(&controller) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    WNDCLASSEXW overlay{};
    overlay.cbSize = sizeof(overlay);
    overlay.lpfnWndProc = OverlayWindowProc;
    overlay.hInstance = g_instance;
    overlay.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    overlay.lpszClassName = kOverlayClass;
    if (!RegisterClassExW(&overlay) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    WNDCLASSEXW settings{};
    settings.cbSize = sizeof(settings);
    settings.lpfnWndProc = SettingsWindowProc;
    settings.hInstance = g_instance;
    settings.hIcon = largeIcon;
    settings.hIconSm = smallIcon;
    settings.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    settings.hbrBackground = nullptr;
    settings.lpszClassName = kSettingsClass;
    if (!RegisterClassExW(&settings) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;

    WNDCLASSEXW palette{};
    palette.cbSize = sizeof(palette);
    palette.lpfnWndProc = PaletteWindowProc;
    palette.hInstance = g_instance;
    palette.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    palette.hbrBackground = nullptr;
    palette.lpszClassName = kPaletteClass;
    if (!RegisterClassExW(&palette) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
    return true;
}

bool IsArgument(int argc, wchar_t** argv, int index, std::wstring_view expected) {
    return index < argc && _wcsicmp(argv[index], std::wstring(expected).c_str()) == 0;
}

int RunSelfTest() {
    int failures = 0;
    const std::string sample =
        R"({"session_id":"thr_123","turn_id":"turn_456","cwd":"C:\\Users\\tester\\项目 Alpha","hook_event_name":"Stop","last_assistant_message":"请提供测试账号"})";
    const SignalPacket packet = PacketFromHookJson(sample);
    if (packet.kind != SignalKind::NeedsInput) ++failures;
    if (std::wstring(packet.session) != L"thr_123") ++failures;
    if (std::wstring(packet.project) != L"项目 Alpha") ++failures;
    if (ProjectNameFromPath(L"C:\\工作区\\网站重构\\") != L"网站重构") ++failures;
    if (ClassifyStoppedTurn(L"无法完成：测试故障") != SignalKind::Failed) ++failures;
    const std::string failedSample =
        R"({"session_id":"thr_123","turn_id":"turn_456","hook_event_name":"Stop","last_assistant_message":"\u65E0\u6CD5\u5B8C\u6210\uFF1A\u6D4B\u8BD5\u6545\u969C"})";
    if (PacketFromHookJson(failedSample).kind != SignalKind::Failed) ++failures;
    if (ExtractJsonString(R"({"value":"a\u4E2Db"})", "value") != "a\xE4\xB8\xAD" "b") ++failures;
    if (BuildHooksJson(L"C:\\Folder With Space\\CodexTaskLight.exe").find(
            "\\\"C:\\\\Folder With Space\\\\CodexTaskLight.exe\\\"") == std::string::npos) {
        ++failures;
    }
    const std::wstring unicodeExecutable = L"C:\\工具 软件\\CodexTaskLight.exe";
    const std::string unicodeHooks = BuildHooksJson(unicodeExecutable);
    if (unicodeHooks.find(JsonEscape(WideToUtf8(unicodeExecutable))) == std::string::npos ||
        unicodeHooks.find("\"commandWindows\"") == std::string::npos) {
        ++failures;
    }
    if (!ContainsAsciiCaseInsensitive("prefix C:\\\\APP\\\\LIGHT.EXE suffix",
                                      "c:\\\\app\\\\light.exe")) {
        ++failures;
    }
    SignalPacket validSignal = TestPacket(SignalKind::Running);
    if (!IsValidSignalPacket(validSignal)) ++failures;
    validSignal.version = kSignalPacketVersion + 1;
    if (IsValidSignalPacket(validSignal)) ++failures;
    validSignal.version = kSignalPacketVersion;
    validSignal.kind = SignalKind::Ignore;
    if (IsValidSignalPacket(validSignal)) ++failures;
    validSignal.kind = SignalKind::Running;
    validSignal.source = SignalSource::CodexSessionLog;
    if (!IsValidSignalPacket(validSignal)) ++failures;
    validSignal.source = static_cast<SignalSource>(3);
    if (IsValidSignalPacket(validSignal)) ++failures;
    if (PacketFromHookJson(sample).source != SignalSource::CodexHook) ++failures;
    const std::string promptSample =
        R"({"session_id":"thr_prompt","hook_event_name":"UserPromptSubmit","prompt":"  更新任务数量  "})";
    if (std::wstring(PacketFromHookJson(promptSample).conversation) != L"更新任务数量") {
        ++failures;
    }
    const std::string userMessage =
        R"({"type":"response_item","payload":{"type":"message","role":"user","content":[{"type":"input_text","text":"更新灯条缩略图"}]}})";
    if (ParseUserConversationPreview(userMessage) != L"更新灯条缩略图") ++failures;
    const std::wstring wrappedPreview = BuildConversationPreview(
        L"<environment_context>internal</environment_context>  修复页面闪烁");
    if (wrappedPreview != L"修复页面闪烁") ++failures;

    const LifecycleEvent started = ParseLifecycleEvent(
        R"({"type":"event_msg","payload":{"type":"task_started","turn_id":"turn-live"}})");
    const LifecycleEvent completed = ParseLifecycleEvent(
        R"({"type":"event_msg","payload":{"type":"task_complete","turn_id":"turn-live","last_agent_message":"ignored"}})");
    const LifecycleEvent aborted = ParseLifecycleEvent(
        R"({"type":"event_msg","payload":{"type":"turn_aborted","turn_id":"turn-live"}})");
    if (started.kind != SignalKind::Running || started.turn != L"turn-live" ||
        completed.kind != SignalKind::Completed || aborted.kind != SignalKind::Failed) {
        ++failures;
    }
    SessionLogCursor metadata{};
    UpdateSessionMetadata(
        R"({"type":"session_meta","payload":{"session_id":"session-live","cwd":"C:\\Work\\Project A"}})",
        metadata);
    if (metadata.session != L"session-live" || metadata.project != L"Project A") ++failures;

    constexpr std::size_t testSlotCount = 4;
    std::array<SessionSlot, kMaxSessionSlotCount> slots{};
    slots[0].occupied = true;
    slots[0].session = L"session-a";
    slots[0].state = SignalKind::Running;
    slots[0].updatedAt = 100;
    if (FindSessionSlot(slots, L"session-a", testSlotCount) != 0) ++failures;
    if (SelectSlotForNewSession(slots, testSlotCount, 200, 30) != 1) ++failures;
    for (std::size_t index = 0; index < testSlotCount; ++index) {
        slots[index].occupied = true;
        slots[index].session = L"session-" + std::to_wstring(index);
        slots[index].state = SignalKind::Running;
        slots[index].updatedAt = 1000 + index;
    }
    slots[2].state = SignalKind::Completed;
    slots[2].updatedAt = 100;
    if (!IsCompletedDimmed(slots[2], 30100, 30)) ++failures;
    if (SelectSlotForNewSession(slots, testSlotCount, 30100, 30) != 2) ++failures;
    slots[1].state = SignalKind::Idle;
    if (SelectSlotForNewSession(slots, testSlotCount, 30100, 30) != 1) ++failures;

    AppSettings normalized = DefaultSettings();
    normalized.thickness = 999;
    normalized.lengthPercent = -20;
    normalized.axisOffset = 99999;
    normalized.taskCount = 999;
    normalized.states[0].periodMs = 1;
    NormalizeSettings(normalized);
    normalized.completedDimDelaySeconds = 999999;
    NormalizeSettings(normalized);
    if (normalized.thickness != 160 || normalized.lengthPercent != 5 ||
        normalized.axisOffset != 4000 || normalized.taskCount != kMaximumTaskCount ||
        normalized.states[0].periodMs != 100 ||
        normalized.completedDimDelaySeconds != 86400) {
        ++failures;
    }
    if (StyleAt(DefaultSettings(), LightStyleSlot::Failed).effect != LightEffect::Blink) {
        ++failures;
    }
    WriteStdOut(failures == 0 ? "SELF_TEST_OK\n" : "SELF_TEST_FAILED\n");
    return failures == 0 ? 0 : 20 + failures;
}

int RunMain(bool background) {
    LoadSettings(g_settings);
    if (!background) EnsureAutoStartRegistration();
    HANDLE mutex = CreateMutexW(nullptr, TRUE, kMutexName);
    if (!mutex) return 10;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (!background) {
            if (HWND existing = FindWindowW(kControllerClass, nullptr)) {
                PostMessageW(existing, kShowSettingsMessage, 0, 0);
            }
        }
        CloseHandle(mutex);
        return 0;
    }

    if (!RegisterWindowClasses()) {
        CloseHandle(mutex);
        return 11;
    }
    g_taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    g_controller = CreateWindowExW(WS_EX_TOOLWINDOW, kControllerClass, kAppName,
                                   WS_OVERLAPPED, 0, 0, 0, 0,
                                   nullptr, nullptr, g_instance, nullptr);
    if (!g_controller) {
        CloseHandle(mutex);
        return 12;
    }
    const bool bridgeStarted = StartSignalPipeServer();
    const bool watcherStarted = StartSessionWatcher();
    WriteRuntimeStatus();
    if (!watcherStarted && !bridgeStarted && !background) {
        MessageBoxW(g_controller,
            L"Codex 状态监听未能启动，暂时无法自动接收任务状态。\n\n"
            L"请确认当前 Windows 用户已经运行过 Codex，然后重新打开本软件。",
            kAppName, MB_OK | MB_ICONERROR);
    }

    if (!background) {
        PostMessageW(g_controller, kShowSettingsMessage, 0, 0);
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        if (g_settingsWindow && IsDialogMessageW(g_settingsWindow, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    ReleaseMutex(mutex);
    CloseHandle(mutex);
    return static_cast<int>(message.wParam);
}

} // namespace

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int) {
    g_instance = instance;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    INITCOMMONCONTROLSEX commonControls{};
    commonControls.dwSize = sizeof(commonControls);
    commonControls.dwICC = ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&commonControls);
    const HRESULT comResult = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int result = 0;

    if (argv && IsArgument(argc, argv, 1, kHookMarker)) {
        const std::string input = ReadStdInUtf8();
        const SignalPacket packet = PacketFromHookJson(input);
        if (packet.kind != SignalKind::Ignore) SendSignalToMain(packet, false);
        if (ExtractJsonString(input, "hook_event_name") == "Stop") WriteStdOut("{}");
        result = 0; // Never break Codex because the visual notifier is unavailable.
    } else if (argv && IsArgument(argc, argv, 1, L"--signal") && argc >= 3) {
        SignalKind kind = SignalKind::Ignore;
        if (_wcsicmp(argv[2], L"idle") == 0) kind = SignalKind::Idle;
        else if (_wcsicmp(argv[2], L"running") == 0) kind = SignalKind::Running;
        else if (_wcsicmp(argv[2], L"needs-input") == 0) kind = SignalKind::NeedsInput;
        else if (_wcsicmp(argv[2], L"completed") == 0) kind = SignalKind::Completed;
        else if (_wcsicmp(argv[2], L"failed") == 0) kind = SignalKind::Failed;
        result = (kind != SignalKind::Ignore && SendSignalToMain(TestPacket(kind), true)) ? 0 : 4;
    } else if (argv && IsArgument(argc, argv, 1, L"--install-hooks")) {
        result = InstallHooks(false) ? 0 : 5;
        WriteStdOut(result == 0 ? "HOOKS_INSTALLED\n" : "HOOKS_INSTALL_FAILED\n");
    } else if (argv && IsArgument(argc, argv, 1, L"--uninstall-hooks")) {
        result = UninstallHooks(false) ? 0 : 6;
        WriteStdOut(result == 0 ? "HOOKS_DISABLED\n" : "HOOKS_DISABLE_FAILED\n");
    } else if (argv && IsArgument(argc, argv, 1, L"--check-hooks")) {
        result = GetConnectionState() == ConnectionState::Connected ? 0 : 7;
        WriteStdOut(result == 0 ? "HOOKS_CONNECTED\n" : "HOOKS_NOT_CONNECTED\n");
    } else if (argv && IsArgument(argc, argv, 1, L"--runtime-status")) {
        std::string status;
        if (ReadFileUtf8(GetRuntimeStatusPath(), status)) {
            WriteStdOut(status);
            result = 0;
        } else {
            WriteStdOut("STATUS_UNAVAILABLE\n");
            result = 9;
        }
    } else if (argv && IsArgument(argc, argv, 1, L"--self-test")) {
        result = RunSelfTest();
    } else if (argv && IsArgument(argc, argv, 1, L"--inspect-hook")) {
        const std::string input = ReadStdInUtf8();
        const SignalPacket packet = PacketFromHookJson(input);
        WriteStdOut("KIND=" + std::to_string(static_cast<std::uint32_t>(packet.kind)) + "\n");
        result = 0;
    } else if (argv && IsArgument(argc, argv, 1, L"--dump-hooks")) {
        WriteStdOut(BuildHooksJson(GetExecutablePath()));
        result = 0;
    } else if (argv && IsArgument(argc, argv, 1, L"--exit")) {
        if (HWND existing = FindWindowW(kControllerClass, nullptr)) {
            result = PostMessageW(existing, kExitMessage, 0, 0) ? 0 : 8;
        } else {
            result = 0;
        }
    } else {
        const bool background = argv && IsArgument(argc, argv, 1, L"--background");
        result = RunMain(background);
    }

    if (argv) LocalFree(argv);
    if (SUCCEEDED(comResult)) CoUninitialize();
    return result;
}
