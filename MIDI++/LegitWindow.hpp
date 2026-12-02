#pragma once
#include <windows.h>
#include <functional>

namespace midi { enum class PerformancePreset; }

void ShowLegitWindow(HWND owner, HFONT font, std::function<void()> onApply);
const wchar_t* PerformancePresetLabel(midi::PerformancePreset preset);
