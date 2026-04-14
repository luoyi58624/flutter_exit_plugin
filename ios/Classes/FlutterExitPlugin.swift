import Flutter
import UIKit

public class FlutterExitPlugin: NSObject, FlutterPlugin {
  public static func register(with registrar: FlutterPluginRegistrar) {
    let channel = FlutterMethodChannel(name: "flutter_exit_plugin", binaryMessenger: registrar.messenger())
    let instance = FlutterExitPlugin()
    registrar.addMethodCallDelegate(instance, channel: channel)
  }

  public func handle(_ call: FlutterMethodCall, result: @escaping FlutterResult) {
    switch call.method {
    case "exitApp":
      result(
        FlutterError(
          code: "unsupported",
          message: "iOS 平台不支持主动退出 App。",
          details: nil
        )
      )
    case "restartApp":
      result(
        FlutterError(
          code: "unsupported",
          message: "iOS 平台不支持主动重启 App。",
          details: nil
        )
      )
    default:
      result(FlutterMethodNotImplemented)
    }
  }
}
