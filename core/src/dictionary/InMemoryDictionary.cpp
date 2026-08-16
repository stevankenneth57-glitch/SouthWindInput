#include "southwind/dictionary/InMemoryDictionary.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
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
  std::ofstream os(path, std::ios::binary | std::ios::trunc);
  if (!os) return false;
  os.write(kMagic, 4);
  WriteU32(os, static_cast<uint32_t>(entries.size()));
  for (const auto& e : entries) {
    WriteStr(os, e.word);
    WriteStr(os, e.pinyin);
    WriteI32(os, e.frequency);
    WriteStr(os, e.type);
  }
  return static_cast<bool>(os);
}

std::vector<WordEntry> LoadBinary(const std::string& path) {
  std::vector<WordEntry> out;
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
  return out;
}

InMemoryDictionary::InMemoryDictionary(std::vector<WordEntry> entries) {
  // 预分配容量避免 rehash（73 万词条，rehash 是大头）
  exact_.reserve(entries.size() * 2);
  first_syl_keys_.reserve(1024);
  for (auto& e : entries) {
    exact_[e.pinyin].push_back(std::move(e));
  }
  // 构建首音节索引
  for (const auto& [key, vec] : exact_) {
    const auto sp = key.find(' ');
    const std::string first = (sp == std::string::npos) ? key : key.substr(0, sp);
    first_syl_keys_[first].push_back(key);
  }
}

InMemoryDictionary::InMemoryDictionary(const std::string& csv_path)
    : InMemoryDictionary(LoadFromCsv(csv_path)) {}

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
  auto it = exact_.find(syllable_seq);
  return it == exact_.end() ? std::vector<WordEntry>{} : it->second;
}

std::vector<WordEntry> InMemoryDictionary::LookupPrefix(const std::string& syllable_prefix,
                                                        size_t limit) const {
  std::vector<WordEntry> out;
  // 只遍历同首音节的 key（二级索引），避免全表扫描
  const auto sp = syllable_prefix.find(' ');
  const std::string first = (sp == std::string::npos) ? syllable_prefix
                                                      : syllable_prefix.substr(0, sp);
  auto it = first_syl_keys_.find(first);
  if (it == first_syl_keys_.end()) return out;
  for (const auto& key : it->second) {
    // 音节边界感知：key == prefix，或 key 以 "prefix "（完整音节后跟空格）开头
    if (key.size() >= syllable_prefix.size() &&
        key.compare(0, syllable_prefix.size(), syllable_prefix) == 0 &&
        (key.size() == syllable_prefix.size() || key[syllable_prefix.size()] == ' ')) {
      auto eit = exact_.find(key);
      if (eit != exact_.end()) {
        out.insert(out.end(), eit->second.begin(), eit->second.end());
      }
    }
  }
  // 按词频降序取 top（partial_sort 只排前 limit 个）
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
