#pragma once
// 南风输入法 · 设置读写（header-only，settings.exe 与 voice_ptt.exe 共用）
// 文件：%APPDATA%\SouthWindInput\settings.json
// 格式：{"voice_hotkey": "F8"}
#include <windows.h>
#include <shlobj.h>
#include <cstdio>
#include <string>

namespace sw_settings {

inline std::string GetPath() {
  char buf[MAX_PATH] = {};
  if (SHGetFolderPathA(nullptr, CSIDL_APPDATA, nullptr, SHGFP_TYPE_CURRENT, buf) != S_OK) {
    return "settings.json";
  }
  return std::string(buf) + "\\SouthWindInput\\settings.json";
}

// 简易 JSON 键值提取："key" : "value"（value 无转义，本项目自用足够）
inline std::string GetValue(const std::string& content, const std::string& key) {
  const std::string k = "\"" + key + "\"";
  size_t pos = content.find(k);
  if (pos == std::string::npos) return "";
  pos = content.find(':', pos + k.size());
  if (pos == std::string::npos) return "";
  pos = content.find('"', pos + 1);
  if (pos == std::string::npos) return "";
  const size_t end = content.find('"', pos + 1);
  if (end == std::string::npos) return "";
  return content.substr(pos + 1, end - pos - 1);
}

inline std::string LoadRaw() {
  FILE* f = nullptr;
  if (fopen_s(&f, GetPath().c_str(), "rb") != 0 || !f) return "";
  std::string content;
  char buf[512];
  size_t n = 0;
  while ((n = fread(buf, 1, sizeof(buf), f)) > 0) content.append(buf, n);
  fclose(f);
  return content;
}

// 语音热键，默认 F8
inline std::string LoadVoiceHotkey() {
  const std::string v = GetValue(LoadRaw(), "voice_hotkey");
  return v.empty() ? "F8" : v;
}

inline bool SaveVoiceHotkey(const std::string& hotkey) {
  const std::string path = GetPath();
  const size_t slash = path.find_last_of("\\/");
  if (slash != std::string::npos) {
    CreateDirectoryA(path.substr(0, slash).c_str(), nullptr);
  }
  const std::string content = "{\n  \"voice_hotkey\": \"" + hotkey + "\"\n}\n";
  FILE* f = nullptr;
  if (fopen_s(&f, path.c_str(), "wb") != 0 || !f) return false;
  fwrite(content.data(), 1, content.size(), f);
  fclose(f);
  return true;
}

}  // namespace sw_settings
