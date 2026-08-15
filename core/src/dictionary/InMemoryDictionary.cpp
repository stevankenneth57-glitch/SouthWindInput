#include "southwind/dictionary/InMemoryDictionary.h"

#include <cstdlib>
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

}  // namespace

InMemoryDictionary::InMemoryDictionary(std::vector<WordEntry> entries) {
  for (auto& e : entries) {
    exact_[e.pinyin].push_back(std::move(e));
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

std::vector<WordEntry> InMemoryDictionary::LookupPrefix(const std::string& syllable_prefix) const {
  std::vector<WordEntry> out;
  for (const auto& [key, entries] : exact_) {
    // 音节边界感知：key == prefix，或 key 以 "prefix "（完整音节后跟空格）开头
    if (key.size() >= syllable_prefix.size() &&
        key.compare(0, syllable_prefix.size(), syllable_prefix) == 0 &&
        (key.size() == syllable_prefix.size() || key[syllable_prefix.size()] == ' ')) {
      out.insert(out.end(), entries.begin(), entries.end());
    }
  }
  return out;
}

}  // namespace sw::dict
