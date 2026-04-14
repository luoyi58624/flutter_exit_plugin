import 'package:flutter/services.dart';

/// 退出/重启应用（主要用于 Android）。
///
/// 通道名：`flutter_exit_plugin`
/// - Android：提供 `exitApp` / `restartApp`
/// - iOS：出于平台规范限制，返回不支持（Dart 侧会 fallback）
class FlutterExitPlugin {
  static const MethodChannel _channel = MethodChannel('flutter_exit_plugin');

  /// 尝试退出应用。
  static Future<bool> exitApp() async {
    try {
      final ok = await _channel.invokeMethod<bool>('exitApp');
      return ok == true;
    } on MissingPluginException {
      return false;
    } on PlatformException {
      return false;
    }
  }

  /// 尝试重启应用（Android 上会重启 launcher activity）。
  static Future<bool> restartApp() async {
    try {
      final ok = await _channel.invokeMethod<bool>('restartApp');
      return ok == true;
    } on MissingPluginException {
      return false;
    } on PlatformException {
      return false;
    }
  }
}

