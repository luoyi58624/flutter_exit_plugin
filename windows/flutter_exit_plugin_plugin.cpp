#include "include/flutter_exit_plugin/flutter_exit_plugin_plugin.h"

#include <flutter/method_channel.h>
#include <flutter/plugin_registrar_windows.h>
#include <flutter/standard_method_codec.h>

#include <windows.h>
#include <shellapi.h>

#include <cstdlib>
#include <memory>
#include <optional>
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

// Custom message used to (re)apply icons asynchronously after window creation.
constexpr UINT kMsgEnsureIcons = WM_APP + 0x51;

struct AppIcons {
  HICON big_icon = nullptr;
  HICON small_icon = nullptr;
};

std::wstring GetCurrentExecutablePath() {
  wchar_t buffer[MAX_PATH];
  const DWORD len = ::GetModuleFileNameW(nullptr, buffer, MAX_PATH);
  if (len == 0 || len >= MAX_PATH) {
    return std::wstring();
  }
  return std::wstring(buffer, len);
}

AppIcons GetOrLoadAppIcons() {
  // Cache across calls; Windows expects icons to remain valid handles.
  static AppIcons icons{};
  if (icons.big_icon != nullptr && icons.small_icon != nullptr) {
    return icons;
  }

  // Prefer loading the app icon directly from the host EXE resources.
  // Flutter's Windows runner uses IDI_APP_ICON = 101 by default.
  HMODULE host_module = ::GetModuleHandleW(nullptr);
  if (host_module != nullptr) {
    if (icons.big_icon == nullptr) {
      const int cx = ::GetSystemMetrics(SM_CXICON);
      const int cy = ::GetSystemMetrics(SM_CYICON);
      icons.big_icon = reinterpret_cast<HICON>(::LoadImageW(
          host_module, MAKEINTRESOURCEW(101), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR));
    }
    if (icons.small_icon == nullptr) {
      const int cx = ::GetSystemMetrics(SM_CXSMICON);
      const int cy = ::GetSystemMetrics(SM_CYSMICON);
      icons.small_icon = reinterpret_cast<HICON>(::LoadImageW(
          host_module, MAKEINTRESOURCEW(101), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR));
    }
  }

  const std::wstring exe_path = GetCurrentExecutablePath();
  if (!exe_path.empty() && (icons.big_icon == nullptr || icons.small_icon == nullptr)) {
    HICON large_icon = nullptr;
    HICON small_icon = nullptr;
    // Extract the first icon from the executable, regardless of resource ID.
    const UINT count =
        ::ExtractIconExW(exe_path.c_str(), 0, &large_icon, &small_icon, 1);
    if (count >= 1) {
      if (icons.big_icon == nullptr && large_icon != nullptr) {
        icons.big_icon = large_icon;
      } else if (large_icon != nullptr) {
        ::DestroyIcon(large_icon);
      }
      if (icons.small_icon == nullptr && small_icon != nullptr) {
        icons.small_icon = small_icon;
      } else if (small_icon != nullptr) {
        ::DestroyIcon(small_icon);
      }
    }
  }

  // Last-resort fallback so WM_GETICON never returns null.
  if (icons.big_icon == nullptr) {
    icons.big_icon = ::LoadIconW(nullptr, IDI_APPLICATION);
  }
  if (icons.small_icon == nullptr) {
    icons.small_icon = ::LoadIconW(nullptr, IDI_APPLICATION);
  }

  return icons;
}

void EnsureWindowIcons(HWND top_level_window) {
  if (top_level_window == nullptr || !::IsWindow(top_level_window)) {
    return;
  }

  // The runner's window-class icon loading can occasionally fail (showing the
  // default "!" icon) or be overwritten later. We force-set both the window's
  // icons and the window class icons.
  const AppIcons icons = GetOrLoadAppIcons();

  if (icons.big_icon != nullptr) {
    ::SendMessageW(top_level_window, WM_SETICON, ICON_BIG,
                   reinterpret_cast<LPARAM>(icons.big_icon));
    ::SetClassLongPtrW(top_level_window, GCLP_HICON,
                       reinterpret_cast<LONG_PTR>(icons.big_icon));
  }
  if (icons.small_icon != nullptr) {
    ::SendMessageW(top_level_window, WM_SETICON, ICON_SMALL,
                   reinterpret_cast<LPARAM>(icons.small_icon));
    ::SetClassLongPtrW(top_level_window, GCLP_HICONSM,
                       reinterpret_cast<LONG_PTR>(icons.small_icon));
  }
}

std::wstring GetDirectoryOfPath(const std::wstring& path) {
  const size_t pos = path.find_last_of(L"\\/");
  if (pos == std::wstring::npos) {
    return std::wstring();
  }
  return path.substr(0, pos);
}

std::wstring QuoteArg(const std::wstring& arg) {
  // Minimal quoting for CreateProcess command line parsing:
  // - Quote if it contains whitespace or quotes.
  // - Escape embedded quotes.
  bool needs_quotes = false;
  for (wchar_t c : arg) {
    if (c == L' ' || c == L'\t' || c == L'"') {
      needs_quotes = true;
      break;
    }
  }
  if (!needs_quotes) {
    return arg;
  }
  std::wstring out;
  out.reserve(arg.size() + 2);
  out.push_back(L'"');
  for (wchar_t c : arg) {
    if (c == L'"') {
      out.append(L"\\\"");
    } else {
      out.push_back(c);
    }
  }
  out.push_back(L'"');
  return out;
}

std::wstring BuildRestartCommandLineArgsOnly() {
  int argc = 0;
  wchar_t* cmd = ::GetCommandLineW();
  if (cmd == nullptr) {
    return std::wstring();
  }
  wchar_t** argv = ::CommandLineToArgvW(cmd, &argc);
  if (argv == nullptr || argc <= 0) {
    if (argv != nullptr) {
      ::LocalFree(argv);
    }
    return std::wstring();
  }

  std::wstring line;
  for (int i = 1; i < argc; i++) {
    if (!line.empty()) {
      line.push_back(L' ');
    }
    line.append(QuoteArg(argv[i]));
  }
  ::LocalFree(argv);
  return line;
}

bool RestartCurrentProcess() {
  const std::wstring exe_path = GetCurrentExecutablePath();
  if (exe_path.empty()) {
    return false;
  }
  // Pass only arguments as lpCommandLine (omit argv[0]/exe path) to avoid any
  // ambiguity in Windows command line parsing.
  const std::wstring args_only = BuildRestartCommandLineArgsOnly();
  const std::wstring exe_dir = GetDirectoryOfPath(exe_path);

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};

  // CreateProcessW may write into the buffer; provide a mutable buffer.
  std::wstring mutable_cmd = args_only;
  if (!::CreateProcessW(
          /*lpApplicationName=*/exe_path.c_str(),
          /*lpCommandLine=*/mutable_cmd.empty() ? nullptr : mutable_cmd.data(),
          /*lpProcessAttributes=*/nullptr,
          /*lpThreadAttributes=*/nullptr,
          /*bInheritHandles=*/FALSE,
          /*dwCreationFlags=*/0,
          /*lpEnvironment=*/nullptr,
          /*lpCurrentDirectory=*/exe_dir.empty() ? nullptr : exe_dir.c_str(),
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

  // Apply icons immediately and also at key window lifecycle moments.
  EnsureWindowIcons(top_level);
  if (registrar != nullptr && top_level != nullptr) {
    registrar->RegisterTopLevelWindowProcDelegate(
        [top_level](HWND hwnd, UINT message, WPARAM wparam,
                    LPARAM lparam) -> std::optional<LRESULT> {
          // Some runner flows can overwrite the icon after plugin registration.
          // Re-apply after create/show/activate, and also via a posted async
          // message to run after the current message finishes processing.
          if (message == WM_GETICON) {
            const AppIcons icons = GetOrLoadAppIcons();
            const WPARAM which = wparam;
            if (which == ICON_SMALL || which == ICON_SMALL2) {
              return reinterpret_cast<LRESULT>(icons.small_icon);
            }
            return reinterpret_cast<LRESULT>(icons.big_icon);
          }

          // Use the actual hwnd provided by the callback; some code paths query
          // icons on focus changes using the message target HWND.
          const HWND target = (hwnd != nullptr) ? hwnd : top_level;

          if (message == WM_NCCREATE || message == WM_CREATE ||
              message == WM_SHOWWINDOW || message == WM_ACTIVATE ||
              message == WM_ACTIVATEAPP || message == WM_NCACTIVATE ||
              message == WM_SETTINGCHANGE || message == WM_DPICHANGED ||
              message == WM_THEMECHANGED) {
            ::PostMessageW(target, kMsgEnsureIcons, 0, 0);
          } else if (message == kMsgEnsureIcons) {
            EnsureWindowIcons(target);
          }
          return std::nullopt;
        });
    // One more async pass right after registration.
    ::PostMessageW(top_level, kMsgEnsureIcons, 0, 0);
  }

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

