#pragma once

#include <windows.h>

#include <array>
#include <cstddef>
#include <string>

inline constexpr int kMinimumTaskCount = 1;
inline constexpr int kMaximumTaskCount = 12;
inline constexpr int kDefaultTaskCount = 4;

enum class LightEffect : int {
    Steady = 0,
    Breathe = 1,
    Blink = 2,
};

enum class BarPosition : int {
    Top = 0,
    Bottom = 1,
    Left = 2,
    Right = 3,
};

enum class BarShape : int {
    Rectangle = 0,
    Rounded = 1,
    Capsule = 2,
};

enum class MonitorMode : int {
    All = 0,
    Primary = 1,
};

enum class LightStyleSlot : std::size_t {
    Running = 0,
    NeedsInput = 1,
    Completed = 2,
    Failed = 3,
};

struct StateStyle {
    COLORREF color = RGB(255, 255, 255);
    LightEffect effect = LightEffect::Steady;
    int periodMs = 1000;
};

struct AppSettings {
    std::array<StateStyle, 4> states{};
    BarPosition position = BarPosition::Top;
    BarShape shape = BarShape::Rectangle;
    MonitorMode monitorMode = MonitorMode::All;
    int taskCount = kDefaultTaskCount;
    int thickness = 12;
    int lengthPercent = 100;
    int edgeOffset = 0;
    int axisOffset = 0;
    int cornerRadius = 10;
    int brightnessPercent = 92;
    int completedDimDelaySeconds = 30;
    bool gradient = true;
};

AppSettings DefaultSettings();
void NormalizeSettings(AppSettings& settings);
bool LoadSettings(AppSettings& settings);
bool SaveSettings(const AppSettings& settings);
std::wstring GetSettingsPath();

StateStyle& StyleAt(AppSettings& settings, LightStyleSlot slot);
const StateStyle& StyleAt(const AppSettings& settings, LightStyleSlot slot);
