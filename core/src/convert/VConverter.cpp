#include "southwind/convert/VConverter.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sstream>

namespace sw::convert {
namespace {

const char* kDigits[] = {"零", "壹", "贰", "叁", "肆", "伍", "陆", "柒", "捌", "玖"};
const char* kLowerDigits[] = {"〇", "一", "二", "三", "四", "五", "六", "七", "八", "九"};

// 整数转中文（不带单位，逐位映射）——用于日期
std::string IntToChineseDigits(long long n) {
  if (n == 0) return "零";
  std::string s = std::to_string(n);
  std::string out;
  for (char c : s) {
    out += kLowerDigits[c - '0'];
  }
  return out;
}

// 整数转中文大写（支持万/亿）
std::string IntToUpperCn(long long n) {
  if (n == 0) return "零";
  if (n < 0) return "负" + IntToUpperCn(-n);

  const char* kBig[] = {"", "万", "亿", "万亿"};
  const char* kSmall[] = {"", "拾", "佰", "仟"};

  // 4 位一组从低位切分
  std::vector<int> segs;  // segs[0] = 最低一组
  long long v = n;
  while (v > 0) {
    segs.push_back(static_cast<int>(v % 10000));
    v /= 10000;
  }

  // 每组的 4 位转中文（含单位），返回空串表示 0
  auto segToCn = [&](int x) -> std::string {
    if (x == 0) return "";
    std::string s = std::to_string(x);
    std::string out;
    while (s.size() < 4) s = "0" + s;  // 补前导零对齐 4 位
    bool zero = false;
    for (int i = 0; i < 4; ++i) {
      int d = s[i] - '0';
      if (d == 0) {
        zero = true;
      } else {
        if (zero && !out.empty()) out += "零";
        zero = false;
        out += kDigits[d];
        out += kSmall[3 - i];
      }
    }
    return out;
  };

  std::string out;
  for (int i = static_cast<int>(segs.size()) - 1; i >= 0; --i) {
    std::string seg = segToCn(segs[i]);
    if (seg.empty()) {
      // 中间为 0 的组：若已输出内容且末尾不是零/万/亿，补"零"
      const bool endsZero = out.size() >= 3 && out.compare(out.size() - 3, 3, "零") == 0;
      const bool endsWan = out.size() >= 3 && out.compare(out.size() - 3, 3, "万") == 0;
      const bool endsYi = out.size() >= 3 && out.compare(out.size() - 3, 3, "亿") == 0;
      if (!out.empty() && !endsZero && !endsWan && !endsYi) {
        out += "零";
      }
      continue;
    }
    // 若本组不是最高组且本组值 < 1000（从非千位开始），且前文已输出非零内容且
    // 末尾不是"零"，补一个"零"衔接（如 10001 = 壹万 + 零 + 壹）
    const bool needsZero = i < static_cast<int>(segs.size()) - 1 && segs[i] < 1000 &&
                           !out.empty();
    const bool endsZero2 = out.size() >= 3 && out.compare(out.size() - 3, 3, "零") == 0;
    if (needsZero && !endsZero2) {
      out += "零";
    }
    out += seg;
    out += kBig[i];
  }
  // 清理结尾零（如 10010 -> 壹万零壹拾，10000 -> 壹万）
  while (out.size() >= 3 && out.compare(out.size() - 3, 3, "零") == 0) {
    out.resize(out.size() - 3);
  }
  if (out.empty()) return "零";
  return out;
}

// 口语数字（搜狗 V 模式默认格式）：12 → 一十二、123 → 一百二十三、105 → 一百零五
std::string IntToSpokenCn(long long n) {
  if (n == 0) return "零";
  if (n < 0) return "负" + IntToSpokenCn(-n);
  const char* kBig[] = {"", "万", "亿"};
  const char* kSmall[] = {"", "十", "百", "千"};
  std::vector<int> segs;
  long long v = n;
  while (v > 0) {
    segs.push_back(static_cast<int>(v % 10000));
    v /= 10000;
  }
  auto segToCn = [&](int x) -> std::string {
    if (x == 0) return "";
    std::string s = std::to_string(x);
    while (s.size() < 4) s = "0" + s;
    std::string out;
    bool zero = false;
    for (int i = 0; i < 4; ++i) {
      const int d = s[i] - '0';
      if (d == 0) {
        zero = true;
      } else {
        if (zero && !out.empty()) out += "零";
        zero = false;
        out += kLowerDigits[d];
        out += kSmall[3 - i];
      }
    }
    return out;
  };
  std::string out;
  for (int i = static_cast<int>(segs.size()) - 1; i >= 0; --i) {
    const std::string seg = segToCn(segs[i]);
    if (seg.empty()) {
      const bool endsZero = out.size() >= 3 && out.compare(out.size() - 3, 3, "零") == 0;
      if (!out.empty() && !endsZero) out += "零";
      continue;
    }
    const bool needsZero = i < static_cast<int>(segs.size()) - 1 && segs[i] < 1000 &&
                           !out.empty();
    const bool endsZero2 = out.size() >= 3 && out.compare(out.size() - 3, 3, "零") == 0;
    if (needsZero && !endsZero2) out += "零";
    out += seg;
    out += kBig[i];
  }
  while (out.size() >= 3 && out.compare(out.size() - 3, 3, "零") == 0) {
    out.resize(out.size() - 3);
  }
  if (out.empty()) return "零";
  return out;
}

// 星期计算（蔡勒公式，0=周日）
int WeekdayOf(int y, int m, int d) {
  if (m < 3) {
    m += 12;
    --y;
  }
  const int c = y / 100;
  const int yy = y % 100;
  int w = (yy + yy / 4 + c / 4 - 2 * c + 26 * (m + 1) / 10 + d - 1) % 7;
  w = (w % 7 + 7) % 7;
  return w;
}

// 简单四则运算解析（只支持 + - * / 和括号，从左到右 + 优先级）
// 返回是否成功
bool EvalExpr(const std::string& expr, double& result) {
  // 递归下降：expr := term (('+'|'-') term)*; term := factor (('*'|'/') factor)*
  size_t pos = 0;
  const std::string& s = expr;

  auto skipSpaces = [&]() {
    while (pos < s.size() && (s[pos] == ' ' || s[pos] == '\t')) ++pos;
  };
  auto parseNumber = [&](double& out) -> bool {
    skipSpaces();
    size_t start = pos;
    bool dot = false;
    while (pos < s.size()) {
      char c = s[pos];
      if (isdigit(static_cast<unsigned char>(c))) {
        ++pos;
      } else if (c == '.' && !dot) {
        dot = true;
        ++pos;
      } else {
        break;
      }
    }
    if (start == pos) return false;
    out = std::strtod(s.substr(start, pos - start).c_str(), nullptr);
    return true;
  };

  // 前向声明
  std::function<double()> parseExpr;
  std::function<double()> parseTerm;
  std::function<double()> parseFactor;

  parseFactor = [&]() -> double {
    skipSpaces();
    if (pos < s.size() && s[pos] == '(') {
      ++pos;
      double v = parseExpr();
      skipSpaces();
      if (pos < s.size() && s[pos] == ')') ++pos;
      return v;
    }
    double v = 0;
    if (!parseNumber(v)) throw std::runtime_error("bad number");
    return v;
  };
  parseTerm = [&]() -> double {
    double v = parseFactor();
    while (true) {
      skipSpaces();
      if (pos < s.size() && (s[pos] == '*' || s[pos] == '/')) {
        char op = s[pos];
        ++pos;
        double rhs = parseFactor();
        if (op == '*') v *= rhs;
        else v /= rhs;
      } else {
        break;
      }
    }
    return v;
  };
  parseExpr = [&]() -> double {
    double v = parseTerm();
    while (true) {
      skipSpaces();
      if (pos < s.size() && (s[pos] == '+' || s[pos] == '-')) {
        char op = s[pos];
        ++pos;
        double rhs = parseTerm();
        if (op == '+') v += rhs;
        else v -= rhs;
      } else {
        break;
      }
    }
    return v;
  };

  try {
    double v = parseExpr();
    skipSpaces();
    if (pos != s.size()) return false;
    result = v;
    return true;
  } catch (...) {
    return false;
  }
}

std::string Trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n");
  if (a == std::string::npos) return "";
  size_t b = s.find_last_not_of(" \t\r\n");
  return s.substr(a, b - a + 1);
}

}  // namespace

std::string VConverter::NumberToUpperCn(long long n) {
  return IntToUpperCn(n);
}

std::string VConverter::MoneyToUpperCn(double v) {
  if (v < 0) return "负" + MoneyToUpperCn(-v);
  if (v >= 1e12) return "金额过大";

  long long yuan = static_cast<long long>(v);
  int fen = static_cast<int>(std::round((v - yuan) * 100));
  // 处理四舍五入进位（如 9.999 -> 10.00）
  if (fen >= 100) {
    ++yuan;
    fen -= 100;
  }

  std::string out = IntToUpperCn(yuan);
  out += "元";
  if (fen == 0) {
    out += "整";
  } else {
    int jiao = fen / 10;
    int fenOnly = fen % 10;
    if (jiao > 0) out += std::string(kDigits[jiao]) + "角";
    if (fenOnly > 0) out += std::string(kDigits[fenOnly]) + "分";
  }
  return out;
}

// 口语金额（搜狗 V 模式默认第一候选）：12.5 → 一十二元五角
std::string VConverter::MoneyToSpokenCn(double v) {
  if (v < 0) return "负" + MoneyToSpokenCn(-v);
  if (v >= 1e12) return "金额过大";

  long long yuan = static_cast<long long>(v);
  int fen = static_cast<int>(std::round((v - yuan) * 100));
  if (fen >= 100) {
    ++yuan;
    fen -= 100;
  }

  std::string out = IntToSpokenCn(yuan);
  out += "元";
  if (fen == 0) {
    out += "整";
  } else {
    int jiao = fen / 10;
    int fenOnly = fen % 10;
    if (jiao > 0) out += std::string(kLowerDigits[jiao]) + "角";
    if (fenOnly > 0) out += std::string(kLowerDigits[fenOnly]) + "分";
  }
  return out;
}

std::string VConverter::DateToUpperCn(int y, int m, int d) {
  std::string out = IntToChineseDigits(y) + "年";
  // 月份/日期 10-19 用「十X」：如 8月16日 -> 八月十六日；10月 -> 十月
  auto numToCn = [](int v) -> std::string {
    if (v < 10) return kLowerDigits[v];
    if (v < 20) return std::string("十") + (v % 10 == 0 ? "" : kLowerDigits[v % 10]);
    if (v < 100) {
      std::string s = std::string(kLowerDigits[v / 10]) + "十";
      if (v % 10 != 0) s += kLowerDigits[v % 10];
      return s;
    }
    return IntToChineseDigits(v);
  };
  out += numToCn(m) + "月";
  out += numToCn(d) + "日";
  return out;
}

std::vector<VConverter::Result> VConverter::Convert(const std::string& body) {
  std::vector<Result> out;
  const std::string b = Trim(body);
  if (b.empty()) return out;

  // ---- 纯数字：大写 + 数字朗读 ----
  {
    bool allDigit = !b.empty();
    for (char c : b) {
      if (!isdigit(static_cast<unsigned char>(c))) {
        allDigit = false;
        break;
      }
    }
    if (allDigit && b.size() <= 18) {
      long long n = std::strtoll(b.c_str(), nullptr, 10);
      out.push_back({IntToUpperCn(n), "大写"});
      // 数字朗读（逐位，用小写数字）
      std::string read;
      for (char c : b) read += kLowerDigits[c - '0'];
      out.push_back({read, "朗读"});
      out.push_back({b, "原样"});
      return out;
    }
  }

  // ---- 金额：数字(可带小数) ----
  {
    bool money = !b.empty();
    int dots = 0;
    for (char c : b) {
      if (!isdigit(static_cast<unsigned char>(c)) && c != '.') {
        money = false;
        break;
      }
      if (c == '.') ++dots;
    }
    if (money && dots <= 1 && b.size() <= 18) {
      double v = std::strtod(b.c_str(), nullptr);
      if (v >= 0 && v < 1e12) {
        // 搜狗习惯：口语大写第一（一十二元五角），财务大写第二
        out.push_back({MoneyToSpokenCn(v), "人民币大写"});
        out.push_back({MoneyToUpperCn(v), "财务大写"});
        return out;
      }
    }
  }

  // ---- 日期：2024-8-16 / 2024/8/16 / 2024.8.16 ----
  {
    std::string sep;
    if (b.find('-') != std::string::npos) sep = "-";
    else if (b.find('/') != std::string::npos) sep = "/";
    else if (b.find('.') != std::string::npos) sep = ".";

    if (!sep.empty()) {
      std::vector<std::string> parts;
      std::stringstream ss(b);
      std::string item;
      while (std::getline(ss, item, sep[0])) {
        parts.push_back(Trim(item));
      }
      if (parts.size() == 3) {
        bool ok = true;
        for (const auto& p : parts) {
          if (p.empty() || p.size() > 4) {
            ok = false;
            break;
          }
          for (char c : p) {
            if (!isdigit(static_cast<unsigned char>(c))) {
              ok = false;
              break;
            }
          }
          if (!ok) break;
        }
        if (ok) {
          int y = std::atoi(parts[0].c_str());
          int m = std::atoi(parts[1].c_str());
          int d = std::atoi(parts[2].c_str());
          if (y > 0 && y <= 9999 && m >= 1 && m <= 12 && d >= 1 && d <= 31) {
            // 搜狗习惯：数字日期带星期第一（2019年1月1日(星期二)），中文日期第二
            const char* kWeek[] = {"日", "一", "二", "三", "四", "五", "六"};
            const std::string wd = std::string("星期") + kWeek[WeekdayOf(y, m, d)];
            out.push_back({std::to_string(y) + "年" + std::to_string(m) + "月" +
                               std::to_string(d) + "日(" + wd + ")",
                           "数字日期"});
            out.push_back({DateToUpperCn(y, m, d), "中文日期"});
            return out;
          }
        }
      }
    }
  }

  // ---- 计算器：以 = 结尾的算式 ----
  if (!b.empty() && b.back() == '=') {
    std::string expr = b.substr(0, b.size() - 1);
    double r = 0;
    if (EvalExpr(expr, r)) {
      // 结果格式化：整数直接输出，小数保留 4 位去尾零
      std::string rstr;
      if (std::fabs(r - std::round(r)) < 1e-9) {
        rstr = std::to_string(static_cast<long long>(std::round(r)));
      } else {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "%.4f", r);
        rstr = buf;
        while (!rstr.empty() && rstr.back() == '0') rstr.pop_back();
        if (!rstr.empty() && rstr.back() == '.') rstr.pop_back();
      }
      out.push_back({rstr, "计算结果"});
      // 中文大写（整数部分）
      long long n = static_cast<long long>(std::round(r));
      if (std::fabs(n) < 1e15) {
        out.push_back({IntToUpperCn(n), "大写"});
      }
      return out;
    }
  }

  return out;
}

}  // namespace sw::convert
