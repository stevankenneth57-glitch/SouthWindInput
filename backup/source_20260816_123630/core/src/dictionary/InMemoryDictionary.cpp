#include "southwind/dictionary/InMemoryDictionary.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <sstream>

namespace sw::dict {
namespace {

std::vector<std::string> Split(const std::string& s, char delim) {
  std::vector<std::string> parts;
  std::string cur;
  std::istringstream ss(s);
  while (std::getline(ss, cur, delim)) {
    parts.push_back(cur);
  }
  return parts;
}

constexpr char kMagic[4] = {'S', 'W', 'D', '1'};

void WriteU32(std::ostream& os, uint32_t v) { os.write(reinterpret_cast<const char*>(&v), 4); }
void WriteI32(std::ostream& os, int32_t v) { os.write(reinterpret_cast<const char*>(&v), 4); }
void WriteU8(std::ostream& os, uint8_t v) { os.write(reinterpret_cast<const char*>(&v), 1); }
bool ReadU32(std::istream& is, uint32_t& v) {
  return static_cast<bool>(is.read(reinterpret_cast<char*>(&v), 4));
}
bool ReadI32(std::istream& is, int32_t& v) {
  return static_cast<bool>(is.read(reinterpret_cast<char*>(&v), 4));
}
bool ReadU8(std::istream& is, uint8_t& v) {
  return static_cast<bool>(is.read(reinterpret_cast<char*>(&v), 1));
}

void WriteStr(std::ostream& os, const std::string& s) {
  WriteU32(os, static_cast<uint32_t>(s.size()));
  os.write(s.data(), static_cast<std::streamsize>(s.size()));
}
bool ReadStr(std::istream& is, std::string& s) {
  uint32_t n = 0;
  if (!ReadU32(is, n) || n > 4096) return false;
  s.resize(n);
  return static_cast<bool>(is.read(&s[0], static_cast<std::streamsize>(n)));
}

}  // namespace

bool SaveBinary(const std::vector<WordEntry>& entries, const std::string& path) {
  // 保存前按 pinyin 排序（LoadBinary 后直接可用，无需再排序/建索引）
  std::vector<WordEntry> sorted = entries;
  std::stable_sort(sorted.begin(), sorted.end(),
                   [](const WordEntry& a, const WordEntry& b) {
                     if (a.pinyin != b.pinyin) return a.pinyin < b.pinyin;
                     return a.frequency > b.frequency;
                   });
  std::ofstream os(path, std::ios::binary | std::ios::trunc);
  if (!os) return false;
  os.write(kMagic, 4);
  WriteU32(os, static_cast<uint32_t>(sorted.size()));
  for (const auto& e : sorted) {
    WriteStr(os, e.word);
    WriteStr(os, e.pinyin);
    WriteI32(os, e.frequency);
    WriteStr(os, e.type);
  }
  return static_cast<bool>(os);
}

std::vector<WordEntry> LoadBinary(const std::string& path) {
  std::vector<WordEntry> out;
#ifdef _WIN32
  // 内存映射读取（比 ifstream 流式快很多：29MB 文件 ~50ms vs ~1s）
  std::wstring wpath(path.begin(), path.end());
  HANDLE hFile = CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (hFile == INVALID_HANDLE_VALUE) return out;
  LARGE_INTEGER sz{};
  if (!GetFileSizeEx(hFile, &sz) || sz.QuadPart < 8) {
    CloseHandle(hFile);
    return out;
  }
  HANDLE hMap = CreateFileMappingW(hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
  if (hMap == nullptr) {
    CloseHandle(hFile);
    return out;
  }
  const char* base = static_cast<const char*>(MapViewOfFile(hMap, FILE_MAP_READ, 0, 0, 0));
  if (base == nullptr) {
    CloseHandle(hMap);
    CloseHandle(hFile);
    return out;
  }
  const char* p = base;
  const char* end = base + sz.QuadPart;
  auto rdU32 = [&](uint32_t& v) -> bool {
    if (p + 4 > end) return false;
    std::memcpy(&v, p, 4);
    p += 4;
    return true;
  };
  auto rdI32 = [&](int32_t& v) -> bool {
    if (p + 4 > end) return false;
    std::memcpy(&v, p, 4);
    p += 4;
    return true;
  };
  auto rdStr = [&](std::string& s) -> bool {
    uint32_t n = 0;
    if (!rdU32(n) || n > 4096 || p + n > end) return false;
    s.assign(p, n);
    p += n;
    return true;
  };
  if (end - p >= 4 && std::memcmp(p, kMagic, 4) == 0) {
    p += 4;
    uint32_t count = 0;
    if (rdU32(count) && count <= 5000000) {
      out.reserve(count);
      for (uint32_t i = 0; i < count; ++i) {
        WordEntry e;
        if (!rdStr(e.word) || !rdStr(e.pinyin)) {
          out.clear();
          break;
        }
        int32_t freq = 0;
        if (!rdI32(freq)) {
          out.clear();
          break;
        }
        e.frequency = freq;
        if (!rdStr(e.type)) {
          out.clear();
          break;
        }
        out.push_back(std::move(e));
      }
    }
  }
  UnmapViewOfFile(base);
  CloseHandle(hMap);
  CloseHandle(hFile);
#else
  std::ifstream is(path, std::ios::binary);
  if (!is) return out;
  char magic[4] = {};
  is.read(magic, 4);
  if (std::memcmp(magic, kMagic, 4) != 0) return out;
  uint32_t count = 0;
  if (!ReadU32(is, count) || count > 5000000) return out;
  out.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    WordEntry e;
    if (!ReadStr(is, e.word) || !ReadStr(is, e.pinyin)) return {};
    int32_t freq = 0;
    if (!ReadI32(is, freq)) return {};
    e.frequency = freq;
    if (!ReadStr(is, e.type)) return {};
    out.push_back(std::move(e));
  }
#endif
  return out;
}

InMemoryDictionary::InMemoryDictionary(std::vector<WordEntry> entries)
    : InMemoryDictionary(std::move(entries), false) {}

InMemoryDictionary::InMemoryDictionary(const std::string& csv_path)
    : InMemoryDictionary(LoadFromCsv(csv_path), false) {}

std::shared_ptr<InMemoryDictionary> InMemoryDictionary::FromSorted(
    std::vector<WordEntry> entries) {
  return std::shared_ptr<InMemoryDictionary>(
      new InMemoryDictionary(std::move(entries), true));
}

InMemoryDictionary::InMemoryDictionary(std::vector<WordEntry> entries, bool already_sorted)
    : sorted_(std::move(entries)) {
  if (!already_sorted) {
    Sort();
  }
  BuildInitialIndex();
}

void InMemoryDictionary::Sort() {
  std::stable_sort(sorted_.begin(), sorted_.end(),
                   [](const WordEntry& a, const WordEntry& b) {
                     if (a.pinyin != b.pinyin) return a.pinyin < b.pinyin;
                     return a.frequency > b.frequency;
                   });
}

std::vector<WordEntry> InMemoryDictionary::LoadFromCsv(const std::string& path) {
  std::vector<WordEntry> entries;
  std::ifstream in(path);
  if (!in) {
    return entries;
  }
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#') {
      continue;
    }
    auto parts = Split(line, ',');
    if (parts.size() < 3) {
      continue;
    }
    WordEntry e;
    e.word = parts[0];
    e.pinyin = parts[1];
    e.frequency = std::atoi(parts[2].c_str());
    e.type = parts.size() > 3 ? parts[3] : "common";
    entries.push_back(std::move(e));
  }
  return entries;
}

std::vector<WordEntry> InMemoryDictionary::Lookup(const std::string& syllable_seq) const {
  // 二分查找：sorted_ 按 pinyin 升序，同一 pinyin 连续
  const auto cmp = [](const WordEntry& e, const std::string& key) { return e.pinyin < key; };
  auto lo = std::lower_bound(sorted_.begin(), sorted_.end(), syllable_seq, cmp);
  if (lo == sorted_.end() || lo->pinyin != syllable_seq) {
    return {};
  }
  std::vector<WordEntry> out;
  for (auto it = lo; it != sorted_.end() && it->pinyin == syllable_seq; ++it) {
    out.push_back(*it);
  }
  return out;
}

std::vector<WordEntry> InMemoryDictionary::LookupPrefix(const std::string& syllable_prefix,
                                                        size_t limit) const {
  std::vector<WordEntry> out;
  // 二分定位第一个 pinyin >= prefix 的词条，然后向后遍历直到不再以 prefix 开头
  const auto cmp = [](const WordEntry& e, const std::string& key) { return e.pinyin < key; };
  auto it = std::lower_bound(sorted_.begin(), sorted_.end(), syllable_prefix, cmp);
  for (; it != sorted_.end(); ++it) {
    const std::string& key = it->pinyin;
    // 音节边界感知：key == prefix，或 key 以 "prefix "（完整音节后跟空格）开头
    if (key.size() >= syllable_prefix.size() &&
        key.compare(0, syllable_prefix.size(), syllable_prefix) == 0 &&
        (key.size() == syllable_prefix.size() || key[syllable_prefix.size()] == ' ')) {
      out.push_back(*it);
    } else if (key.size() >= syllable_prefix.size() &&
               key.compare(0, syllable_prefix.size(), syllable_prefix) > 0) {
      // 已越过 prefix 区间（key > prefix 且不再以 prefix 开头）
      break;
    }
  }
  // 按词频降序取 top（避免字典序截断把高频词挤掉）
  if (limit > 0 && out.size() > limit) {
    std::partial_sort(out.begin(), out.begin() + static_cast<ptrdiff_t>(limit), out.end(),
                      [](const WordEntry& a, const WordEntry& b) {
                        return a.frequency > b.frequency;
                      });
    out.resize(limit);
  }
  return out;
}

void InMemoryDictionary::BuildInitialIndex() {
  initial_index_.clear();
  initial_index_.reserve(sorted_.size());
  for (size_t i = 0; i < sorted_.size(); ++i) {
    initial_index_.emplace_back(InitialsOf(sorted_[i].pinyin), i);
  }
  std::stable_sort(initial_index_.begin(), initial_index_.end(),
                   [](const std::pair<std::string, size_t>& a,
                      const std::pair<std::string, size_t>& b) {
                     return a.first < b.first;
                   });
}

std::string InMemoryDictionary::InitialsOf(const std::string& pinyin) {
  std::string out;
  size_t pos = 0;
  while (pos < pinyin.size()) {
    const size_t sp = pinyin.find(' ', pos);
    const std::string syl =
        pinyin.substr(pos, sp == std::string::npos ? std::string::npos : sp - pos);
    if (!syl.empty()) {
      out += static_cast<char>(syl[0]);
    }
    if (sp == std::string::npos) break;
    pos = sp + 1;
  }
  return out;
}

std::vector<WordEntry> InMemoryDictionary::LookupInitialPrefix(const std::string& initials,
                                                               size_t limit) const {
  std::vector<WordEntry> out;
  if (initials.empty()) {
    return out;
  }
  // 二分定位第一个首字母序列 >= initials 的词条
  const auto cmp = [](const std::pair<std::string, size_t>& p, const std::string& key) {
    return p.first < key;
  };
  auto it = std::lower_bound(initial_index_.begin(), initial_index_.end(), initials, cmp);
  for (; it != initial_index_.end(); ++it) {
    const std::string& key = it->first;
    if (key.size() >= initials.size() &&
        key.compare(0, initials.size(), initials) == 0) {
      out.push_back(sorted_[it->second]);
    } else if (key.size() >= initials.size() &&
               key.compare(0, initials.size(), initials) > 0) {
      // 已越过 initials 区间
      break;
    }
  }
  if (limit > 0 && out.size() > limit) {
    std::partial_sort(out.begin(), out.begin() + static_cast<ptrdiff_t>(limit), out.end(),
                      [](const WordEntry& a, const WordEntry& b) {
                        return a.frequency > b.frequency;
                      });
    out.resize(limit);
  }
  return out;
}

}  // namespace sw::dict
