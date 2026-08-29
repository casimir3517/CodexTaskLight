# Codex Task Light v1.4.0

[English](README.md) | 简体中文

Codex Task Light 是一个面向 Windows 11 的免安装任务灯条。它监听 Codex 在本机写入的任务生命周期记录，识别任务开始、完成和异常中止；不访问网络，也不读取或上传项目文件。程序使用原生 Win32 编写并静态链接运行库：目标电脑不需要安装 Python、.NET、Node.js 或 Visual C++ 运行库，一个 EXE 即可运行。

当前版本以 Codex 会话状态监听为主通道，以 Codex Hooks 和仅限本机的 Windows 命名管道为备用通道。命名管道禁止远程连接，不接收命令或文件，也不返回任何数据。

当前软件版本：**v1.4.0**。

## 使用方法

1. 将 `CodexTaskLight.exe` 复制到任意可写目录（例如桌面或自己的工具文件夹），双击打开“灯光设置”。无需安装。
2. 顶部显示“Codex 状态监听已就绪”后，直接在任意 Codex 任务中发送消息；新任务和已有任务都可以。
3. 收到第一个真实任务事件后，顶部会变为绿色“Codex 已成功连接”。任务执行时显示蓝灯，完成时自动切换成绿灯。
4. 使用“预览动画”检查效果，或选择“拖动调整灯条”，直接拖动灯条本体与白色控制点修改位置、长度和厚度。
5. 选择“保存并应用”。
6. 关闭设置窗口后，程序仍常驻任务栏通知区域。再次双击程序或双击托盘图标即可重新打开设置。

第一次正常双击运行时，程序会为当前用户登记开机自启动，确保重启电脑后监听器仍在托盘中运行；不需要管理员权限。可在 Windows 11 的“设置 → 应用 → 启动”中关闭。

## 可调参数

- 四种状态可以分别选择颜色，以及常亮、呼吸或闪烁效果；点击颜色按钮会打开 24 色调色盘，“更多颜色”可选择任意 RGB 颜色。
- 动画周期范围为 100–10000 毫秒；数值越小，动画越快。
- 灯条可放在屏幕顶部、底部、左侧或右侧。
- 可选择全部显示器或仅主显示器。
- 可选择矩形、圆角或胶囊形状；形状选项带有缩略图，并可调整厚度、长度、圆角、屏幕边距和沿屏幕边缘的偏移量。
- 直接调整模式下，拖动灯条本体可移动，拖动白色边界或控制点可缩放；数值框会同步更新。
- 可在界面中选择同时显示 1–12 个任务槽位；同一会话在结束前始终使用原槽位，文字显示为“项目名 - 对话开头”。
- 可调整最高亮度、柔和渐变，以及任务完成后自动降亮的等待秒数。填 `0` 表示保持完成状态的原亮度。

默认情况下，设置保存在 `CodexTaskLight.exe` 同目录的 `CodexTaskLight.ini`。复制 EXE 和 INI 即可带走个人设置；删除 INI 会恢复默认值。如果 EXE 位于只读目录，程序会自动改用 `%LOCALAPPDATA%\CodexTaskLight\CodexTaskLight.ini`，无需管理员权限。

界面采用 Windows 11 系统圆角和背景材质，并使用接近 iOS 观感的 `Segoe UI Variable Display / Text` 字体层级；中文由系统的 `Microsoft YaHei UI` 自动补字。这样无需随程序分发受 Apple 授权限制的 SF Pro 或苹方字体，在不同 Windows 11 电脑上也能保持清晰稳定。

## 灯光状态

- 蓝色缓慢呼吸：Codex 正在执行任务。
- 橙色呼吸：Codex 等待你的批准、回答或补充信息。
- 绿色常亮：任务完成；默认 30 秒后降为柔和暗绿色，但仍保留原会话槽位。
- 红色闪烁：最终回复显示任务失败或被阻塞。
- 无灯光：当前空闲，或提示已确认。

灯条从左到右（竖向布局时从上到下）对应界面中选择的任务槽位。右键托盘图标可以查看每个槽的“项目名 - 对话开头”和当前状态。在托盘菜单选择“确认并清除提示”，可以熄灭已经完成、失败或等待输入的槽位；仍在运行的任务不会被清除，会话下一次活动时仍优先回到原槽位。

## 连接机制和隐私

主通道使用 Windows 的目录变更通知监听 `%USERPROFILE%\.codex\sessions`。程序从新增记录中提取 `task_started`、`task_complete`、`turn_aborted`、会话 ID、任务 ID、工作目录末级名称，以及最近一条用户消息的前 14 个字用于灯条和托盘标识。该短摘要仅保存在当前进程内，不写入配置或状态文件；程序不读取项目文件，也不向网络上传任何数据。`task_complete` 会直接切换为绿色，因此不再依赖不稳定的 `Stop` Hook 推断。

程序仍兼容 `UserPromptSubmit`、`PermissionRequest`、`Stop` 和 `SessionEnd` 四类旧版 Hooks，作为会话监听不可用时的备用通道。Hook 直接调用同一个 `CodexTaskLight.exe`，不依赖 Python 或批处理脚本，并通过仅限本机的命名管道发送固定长度状态包。

程序优先使用环境变量 `CODEX_HOME` 指定的 Codex 配置目录；未设置时使用 `%USERPROFILE%\.codex`。因此它兼容默认安装以及自定义 Codex 配置目录，路径中包含空格或中文也可以使用。

请保持主程序在托盘中运行。如果移动或改名 EXE，重新双击一次即可刷新开机启动路径；灯光设置仍跟随同目录的 INI 文件。

如果已经存在自己维护的 `~/.codex/hooks.json`，程序不会覆盖它。会话监听不要求安装或信任 Hooks。由于 Codex 会话记录格式可能随未来版本变化，升级 Codex 后若顶部长期无法变成“已成功连接”，请使用仓库最新版。

## 构建

已安装 Visual Studio 2022 Build Tools 和 Windows SDK 时，在 PowerShell 中运行：

```powershell
.\scripts\build.ps1 -Configuration Release
```

发布文件位于 `release\CodexTaskLight.exe`。构建会同时生成：

- `CodexTaskLight-win11-x64-single-file.zip`：只有一个可执行文件，适合直接发给其他电脑。
- `CodexTaskLight-win-x64-portable.zip`：可执行文件加使用说明。

发布脚本会自动检查 EXE 的 DLL 依赖，并在隔离目录中模拟一台新电脑：把 EXE 放到中文/空格路径、使用自定义 `CODEX_HOME`、启动独立主进程，按 Codex 的真实 JSONL 格式写入 `task_started` 与 `task_complete`，验证蓝灯到绿灯的状态切换，并检查 Hooks 备用通道和五种灯光状态，然后才生成压缩包。

当前测试版没有商业代码签名证书，因此从网络下载到另一台电脑时，Windows 可能显示“未知发布者”。这与运行环境无关；正式公开分发时建议使用可信代码签名证书。

## 命令行测试

```powershell
.\release\CodexTaskLight.exe --signal running
.\release\CodexTaskLight.exe --signal needs-input
.\release\CodexTaskLight.exe --signal completed
.\release\CodexTaskLight.exe --signal failed
.\release\CodexTaskLight.exe --signal idle
.\release\CodexTaskLight.exe --runtime-status
```

`--signal` 只用于预览和开发测试，不能证明 Codex 已连接。GUI 顶部显示绿色“Codex 已成功连接”，且 `--runtime-status` 中 `source` 为 `codex-session-log`，才表示程序确实收到过真实 Codex 任务事件。
