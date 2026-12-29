/*
 * TcpStreamServer.cpp —— WiFi AP + TCP 推流服务实现
 */
#include "TcpStreamServer.h"

TcpStreamServer::TcpStreamServer(uint16_t port, uint32_t fs)
  : _server(port), _fs(fs), _bufLen(0) {}

void TcpStreamServer::begin(const char* ssid, const char* pass) {
  WiFi.mode(WIFI_AP);
  WiFi.softAP(ssid, pass);
  _server.begin();
  _bufLen = 0;
}

void TcpStreamServer::ensureClient() {
  if (_client && _client.connected()) return;

  WiFiClient c = _server.available();
  if (c) {
    _client = c;
    _client.setNoDelay(true);       // 关闭 Nagle，降低延迟
    _bufLen = 0;
    DataProtocol::writeHeader(_client, _fs);
  }
}

bool TcpStreamServer::connected() {
  if (_client && !_client.connected()) { _bufLen = 0; } // 掉线即清缓冲
  return _client && _client.connected();
}

void TcpStreamServer::push(const char* line, size_t len) {
  if (!connected()) return;
  if (_bufLen + len >= BUF_SIZE) flush();
  memcpy(_buf + _bufLen, line, len);
  _bufLen += len;
}

void TcpStreamServer::flush() {
  if (_bufLen == 0) return;
  if (connected()) _client.write((const uint8_t*)_buf, _bufLen);
  _bufLen = 0;
}

IPAddress TcpStreamServer::ip() { return WiFi.softAPIP(); }
