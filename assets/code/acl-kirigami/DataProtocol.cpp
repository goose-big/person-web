/*
 * DataProtocol.cpp —— 数据协议实现
 */
#include "DataProtocol.h"

void DataProtocol::writeHeader(WiFiClient& c, uint32_t fs) {
  c.printf("#fs,%lu\n", (unsigned long)fs);
}

size_t DataProtocol::format(char* buf, size_t n, uint32_t idx, int pvdf, long hx) {
  return snprintf(buf, n, "%lu,%d,%ld\n", (unsigned long)idx, pvdf, hx);
}
