# Amp-Niflheim

**Melancholy Dolphin** · v0.1.1 · Windows x64 · VST3 / Standalone

A JCM800-inspired guitar amp simulator for Norwegian black metal, with Stock and Modified circuits, three cabinet models, and custom impulse responses.

Amp-Niflheim 为高速轮拨和不协和双音设计。默认预设 **01 Eternal Winter** 使用 MODIFIED 电路和 Frost 1960 箱体。想听清改装前后的区别，保持旋钮和箱体不变，直接切换左侧的 STOCK / MODIFIED 拨杆。

**[下载 Windows x64 发行包](https://github.com/SadBigDolphin/Amp-Niflheim/releases/download/v0.1.1/Amp-Niflheim-0.1.1-Windows-x64.zip)** · [发行说明](https://github.com/SadBigDolphin/Amp-Niflheim/releases/tag/v0.1.1) · [参数清单](effect_plugins/Niflheim/parameters.json)

![Amp-Niflheim 主界面](docs/Niflheim.png)

## 安装与试听

1. 解压 Windows x64 发行包。使用宿主时，将完整的 `Amp-Niflheim.vst3` 文件夹复制到 `C:\Program Files\Common Files\VST3`，重新扫描插件并加载到吉他音轨。使用独立版时，打开 `Amp-Niflheim.exe`，选择声卡输入和监听输出，先调低监听音量。
2. 输入吉他干声，或把包内的 `Synthetic-DI.wav` 放到宿主音轨上循环播放。用 INPUT 调整进入箱头的电平，GAIN 控制前级失真，MASTER 推动后级，OUTPUT 调节最终音量。
3. `Stock-Modified.wav` 和 `Stock-Modified-4x.wav` 各有十秒。前五秒为 STOCK，后五秒为 MODIFIED，使用同一段合成拨弦并匹配均方根电平。两份文件分别使用 OFF 和 4× 过采样。

## 调音

上排六个旋钮在两种模式下共用。下排五个旋钮在 STOCK 下变暗，仍可编辑和自动化，切回 MODIFIED 后使用最新值。

| 旋钮 | 向右旋转时的变化 |
| --- | --- |
| FROST | 减少进入失真级的低频，让低音弦更紧凑 |
| GRIT | 加强不对称削波，增加砂砾感 |
| RAZOR | 突出拨片起音和刮弦细节 |
| HOLLOW | 加深并移动中低频凹陷 |
| STORM | 加强后级压缩，延长恢复时间，让连续轮拨更连贯 |

- 点击顶部名称选择十组预设。预设只切换模式、面板的 11 个旋钮和箱体型号。按住 Shift 拖动可微调，双击恢复默认值。
- 点击 HIGH / LOW 切换输入灵敏度，LOW 衰减 12 dB。关闭 POWER 可旁通整个效果器并保持延迟对齐。
- OS 默认 **OFF**，按宿主采样率运行。点击可切换至 4× FIR 过采样以减少混叠。工程会保存选择，旧版 v0.1.0 工程沿用 4×。两档延迟均为 61 个采样点，在 48 kHz 下约 1.27 ms。
- GATE 和 EQ 默认关闭。CAB 提供 Frost 1960、Ancient 412 和 Black 412 三个箱体模型，MIC BLEND 从明亮的动圈音色过渡到偏暗的铝带音色。使用外部箱体时可单独关闭 CAB。

## 导入箱体 IR

在 CAB 页点击 **LOAD WAV**，选择单声道或立体声 WAV，确认 CAB 已开启。支持最大 4 MiB、8–384 kHz 的文件。插件重采样后使用开头最多 4096 个采样点，在 48 kHz 下约 85 ms。建议先去掉头部静音。导入后请检查峰值，输出端没有限幅器。

原始 WAV 会嵌入工程，移动文件后仍可恢复。选择内置箱体会保留已导入的 IR，重新选择 User IR 即可使用。未导入文件时，User IR 使用 Frost 1960。

## 从源码构建

需要支持 C++20 的编译器、CMake 3.22 或更新版本，以及 [JUCE](https://github.com/juce-framework/JUCE) 源码。本版使用 JUCE 9.0.7 和 Visual Studio 2026 的 C++ 桌面开发工具。将 JUCE 源码放入仓库根目录的 `JUCE/`，或在配置命令末尾加上 `-DJUCE_SOURCE_DIR="D:/path/to/JUCE"`。

在仓库根目录的同一 PowerShell 会话中运行以下命令。

```powershell
./Enter-DevShell.ps1
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DNIFLHEIM_TESTS=ON
cmake --build build --config Release --target Niflheim_VST3 Niflheim_Standalone NiflheimChecks NiflheimHost --parallel 1 -- /nr:false

$dir = "build/effect_plugins/Niflheim"
& "$dir/Release/NiflheimChecks.exe"
& "$dir/NiflheimHost_artefacts/Release/NiflheimHost.exe" "$dir/Niflheim_artefacts/Release/VST3/Amp-Niflheim.vst3"
```

构建产物位于 `build/effect_plugins/Niflheim/Niflheim_artefacts/Release/`。测试截图和对比音频位于 `build/effect_plugins/Niflheim/checks/`。

JUCE 测试宿主已在 44.1、48 和 96 kHz 下验证单声道及立体声 VST3。自动测试覆盖 27 个参数、预设、过采样切换、延迟补偿、实例隔离和 IR 恢复。音色采用简化电路与箱体模型，试听使用合成 DI。尚未在 FL Studio 中实测或通过真实吉他录音校准。
