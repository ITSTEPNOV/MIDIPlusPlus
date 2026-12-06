<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · **简体中文** · [हिन्दी](README.hi.md) · [Español](README.es.md) · [العربية](README.ar.md) · [Français](README.fr.md) · [বাংলা](README.bn.md) · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** 可以将 MIDI 文件或 MIDI 键盘演奏发送到 Roblox 的虚拟钢琴，以及其他接收键盘输入的应用。

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

MIDI++ 由 Zeph（Zephkek）开发。我创建了这个分支，以他的工作为基础继续开发。[MIDI++ 原项目](https://github.com/Zephkek/MIDIPlusPlus)

## 功能
- **每个音符都能发声。** 重按前先松开已按下的键。共用同一个按键的音符（例如 `t` 和 `T`）即使在同一和弦里也能同时演奏，较长的音符会持续按住。
- **低延迟。** 实时播放线程使用高分辨率计时器。每个和弦调用一次 `SendInput`，优先发送新音符。
- **内核流式 MIDI 输入**使用 KSMidi，WinMM 作为备用方案。
- **Black MIDI。** 大约半秒可加载五百万个音符，并按时播放。
- **仅限游戏窗口。** 切换到其他应用时松开所有按键并暂停。点击 MIDI++ 时播放继续。
- **输出模式。** Keys（适用于 Roblox 的美式键盘位置）、Typed（当前键盘布局）和 MidiConnect。
- **支持速度、调性、力度曲线、演奏预设、逐轨静音和独奏，以及浅色和深色主题。**
- **自动移调。** 检测乐曲调性并调整游戏钢琴，使演奏更多使用无修饰键的按键，同时保留实际音高。在 `config.json` 中启用 `AUTO_TRANSPOSE.ENABLED`。

## 快速开始
1. 下载并解压最新版本，然后运行 `MIDI++.exe`。
2. 将 `.mid` 文件放进 `midi` 文件夹，选择一首曲子。
3. 点击游戏窗口，然后按 **F1**，也可以在 MIDI++ 中点击 **Play**。

**F1** 播放或暂停，**F2** 后退 10 秒，**F3** 快进 10 秒，**F4** 停止并松开全部按键。若游戏以管理员身份运行，MIDI++ 也需以相同权限运行。

## 演奏预设

点击 **Style…**，选择 **Original**、**Beginner**、**Intermediate**、**Maestro**、**Superman** 或 **Manual**，再点击 **Apply**。试听和游戏使用同一份处理后的乐谱。所有预设默认启用 **Stagger chords**，包括 Original 和 Manual。在 Original 中关闭它可保留原始时序。Superman 保留音高、力度和速度。Beginner 加入短暂迟疑，并可选择省略和弦内声部音符或快速重复音。Manual 可调整时序、跳音和停顿。乐曲重新加载时会保留当前位置，实时 MIDI 输入保持原有行为。

## 配置

`config.json` 位于 `MIDI++.exe` 旁。`KEY_MAPPINGS` 接受美式键盘字符（包括标点）、`ctrl+q` 之类的组合以及 `VK_SPACE` 之类的按键名称。`MIDI_SETTINGS.LIVE_WAIT_MODE` 可选 `BLOCK`（默认）、`SPIN_THEN_BLOCK` 和 `SPIN`。无法读取的值会回退到默认值，并记录到日志。

## 播放模型生成的音符

将模型输出保存为 `name.notes.json`，放到 `midi` 文件夹，并点击 **Refresh**。选择乐曲后点击 **Preview audio** 试听，或者点击 **Load** 再按 **Play** 将音符发送到游戏。MIDI++ 直接读取音符事件，两种输出都使用选定的演奏预设。

```json
{
  "version": 1,
  "bpm": 120,
  "notes": [
    { "start_ms": 0, "duration_ms": 300, "note": 62, "velocity": 90 },
    { "start_ms": 0, "duration_ms": 280, "note": 65, "velocity": 78 },
    { "start_ms": 350, "duration_ms": 240, "note": 69, "velocity": 84 }
  ]
}
```

时间以整数毫秒表示，MIDI 音高为 0–127，力度为 1–127。88 键钢琴使用音符 21–108。将多个音符设置为相同的开始时间即可形成和弦。当音符对应同一个琴键时，避免让同音高音符重叠。可选字段 `bpm` 默认为 120，为演奏预设提供速度参考。

试试原创的八小节示例 [Midnight Lantern](../examples/Midnight%20Lantern.notes.json)。

## 演示

[低延迟](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [按键重映射](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## 构建

需要 Windows 10/11 和 Visual Studio 2022 或更高版本，并安装 C++ 桌面开发工作负载。打开 `MIDI++.sln`，构建 `Release x64`。可执行文件位于 `x64/Release`。在 Visual Studio 2026 中接受工具集升级提示，或运行 `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`。

## 开发计划

- **音频转 MIDI 导入。** 使用从已知 MIDI 渲染的录音评估 [NeuralNote](https://github.com/DamRsn/NeuralNote)，对比乐器声部、音符时序和鼓点。先试听导出的 MIDI。结果合适时，再评估 [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) 作为本地引擎。MuScriptor 模型权重采用 CC BY-NC 4.0。

## 致谢

感谢 **Gene** 和 MIDI++ 社区提供反馈与支持。实时输入使用 [KSMidi](https://github.com/Zephkek/KSMidi)（MIT）。

## 许可证

GPL-3.0。参见 [LICENSE](../../LICENSE)。
