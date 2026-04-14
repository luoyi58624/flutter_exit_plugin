# flutter_exit_plugin

用于**退出** / **重启** Flutter 应用的插件（主要面向桌面端与 Android）。

> 注意：移动端（尤其 iOS）出于平台规范限制，通常不建议主动退出/重启 App。

## 功能

- **退出应用**：`FlutterExitPlugin.exitApp()`
- **重启应用**：`FlutterExitPlugin.restartApp()`

## 平台支持

| 平台 | exitApp | restartApp | 说明 |
| --- | --- | --- | --- |
| Android | ✅ | ✅ | `restartApp` 会拉起 launcher activity 后退出当前进程 |
| iOS | ❌ | ❌ | 返回不支持（Dart 侧会捕获并返回 `false`） |
| Windows | ✅ | ✅ | `restartApp` 会启动新进程后关闭旧窗口 |

## 安装

在你的工程 `pubspec.yaml` 中添加依赖：

```yaml
dependencies:
  flutter_exit_plugin: ^0.0.1
```

然后执行：

```bash
flutter pub get
```

## 用法

```dart
import 'package:flutter_exit_plugin/flutter_exit_plugin.dart';

// 退出
final okExit = await FlutterExitPlugin.exitApp();

// 重启
final okRestart = await FlutterExitPlugin.restartApp();
```

## 注意事项（尤其是 Windows）

- **发布构建时更可靠**：重启/退出涉及进程与窗口生命周期，建议优先在 `--release` 下验证。
- **重复重启时构建失败**：如果你一边运行（或刚重启）一边执行 `flutter build windows`，可能因 DLL/EXE 占用导致 `Permission denied`。先关闭运行中的程序再构建即可。

## 许可证

MIT，详见 `LICENSE`。

