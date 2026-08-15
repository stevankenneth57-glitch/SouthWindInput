#include <cstdio>
#include <string>
#include "southwind/convert/VConverter.h"

void dump(const std::string& s) {
  printf("  ");
  for (unsigned char c : s) printf("%02x ", c);
  printf(" | %s\n", s.c_str());
}

int main() {
  printf("NumberToUpperCn(123):\n");
  dump(sw::convert::VConverter::NumberToUpperCn(123));
  printf("NumberToUpperCn(10):\n");
  dump(sw::convert::VConverter::NumberToUpperCn(10));
  printf("NumberToUpperCn(10000):\n");
  dump(sw::convert::VConverter::NumberToUpperCn(10000));
  printf("NumberToUpperCn(10001):\n");
  dump(sw::convert::VConverter::NumberToUpperCn(10001));
  return 0;
}
