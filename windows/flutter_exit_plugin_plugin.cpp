#include "include/flutter_exit_plugin/flutter_exit_plugin_plugin.h"

#include <flutter/method_channel.h>
#include <flutter/plugin_registrar_windows.h>
#include <flutter/standard_method_codec.h>

#include <windows.h>

#include <cstdlib>
#include <memory>
#include <string>

namespace flutter_exit_plugin {

class FlutterExitPluginPlugin : public flutter::Plugin {
 public:
  static void RegisterWithRegistrar(flutter::PluginRegistrarWindows* registrar);

  explicit FlutterExitPluginPlugin(HWND top_level_window) : top_level_window_(top_level_window) {}
  ~FlutterExitPluginPlugin() override = default;

  FlutterExitPluginPlugin(const FlutterExitPluginPlugin&) = delete;
  FlutterExitPluginPlugin& operator=(const FlutterExitPluginPlugin&) = delete;

 private:
  void RequestClose();

  void HandleMethodCall(
      const flutter::MethodCall<flutter::EncodableValue>& method_call,
      std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result);

  HWND top_level_window_ = nullptr;
};

namespace {

std::wstring DuplicateCommandLine() {
  // CreateProcessW may modify the buffer, so we must provide a writable copy.
  const wchar_t* cmd = ::GetCommandLineW();
  if (cmd == nullptr) {
    return std::wstring();
  }
  return std::wstring(cmd);
}

bool RestartCurrentProcess() {
  std::wstring cmdline = DuplicateCommandLine();
  if (cmdline.empty()) {
    return false;
  }

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};

  // CreateProcessW may write into the buffer; provide a mutable buffer.
  std::wstring mutable_cmd = cmdline;
  if (!::CreateProcessW(
          /*lpApplicationName=*/nullptr,
          /*lpCommandLine=*/mutable_cmd.data(),
          /*lpProcessAttributes=*/nullptr,
          /*lpThreadAttributes=*/nullptr,
          /*bInheritHandles=*/FALSE,
          /*dwCreationFlags=*/0,
          /*lpEnvironment=*/nullptr,
          /*lpCurrentDirectory=*/nullptr,
          /*lpStartupInfo=*/&si,
          /*lpProcessInformation=*/&pi)) {
    return false;
  }

  ::CloseHandle(pi.hThread);
  ::CloseHandle(pi.hProcess);
  return true;
}

}  // namespace

void FlutterExitPluginPlugin::RegisterWithRegistrar(
    flutter::PluginRegistrarWindows* registrar) {
  auto channel =
      std::make_unique<flutter::MethodChannel<flutter::EncodableValue>>(
          registrar->messenger(), "flutter_exit_plugin",
          &flutter::StandardMethodCodec::GetInstance());

  HWND top_level = nullptr;
  if (registrar != nullptr) {
    if (auto* view = registrar->GetView()) {
      HWND view_hwnd = view->GetNativeWindow();
      if (view_hwnd != nullptr) {
        top_level = ::GetAncestor(view_hwnd, GA_ROOT);
        if (top_level == nullptr) {
          top_level = view_hwnd;
        }
      }
    }
  }

  auto plugin = std::make_unique<FlutterExitPluginPlugin>(top_level);

  channel->SetMethodCallHandler(
      [plugin_pointer = plugin.get()](const auto& call, auto result) {
        plugin_pointer->HandleMethodCall(call, std::move(result));
      });

  registrar->AddPlugin(std::move(plugin));
}

void FlutterExitPluginPlugin::RequestClose() {
  // Prefer closing the top-level window. This results in much faster and more
  // consistent shutdown than posting WM_QUIT directly, and avoids visible hangs.
  if (top_level_window_ != nullptr && ::IsWindow(top_level_window_)) {
    ::PostMessageW(top_level_window_, WM_CLOSE, 0, 0);
  }
  // Fallback/extra nudge to exit message loop if WM_CLOSE isn't handled.
  ::PostQuitMessage(0);
}

void FlutterExitPluginPlugin::HandleMethodCall(
    const flutter::MethodCall<flutter::EncodableValue>& method_call,
    std::unique_ptr<flutter::MethodResult<flutter::EncodableValue>> result) {
  const std::string& method = method_call.method_name();

  if (method == "exitApp") {
    result->Success(flutter::EncodableValue(true));
    RequestClose();
    return;
  }

  if (method == "restartApp") {
    const bool ok = RestartCurrentProcess();
    result->Success(flutter::EncodableValue(ok));
    if (ok) {
      RequestClose();
    }
    return;
  }

  result->NotImplemented();
}

}  // namespace flutter_exit_plugin

void FlutterExitPluginPluginRegisterWithRegistrar(
    FlutterDesktopPluginRegistrarRef registrar) {
  flutter_exit_plugin::FlutterExitPluginPlugin::RegisterWithRegistrar(
      flutter::PluginRegistrarManager::GetInstance()
          ->GetRegistrar<flutter::PluginRegistrarWindows>(registrar));
}

