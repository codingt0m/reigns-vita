#include "engine/json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace reigns {

static const Json kNull;

const Json& Json::operator[](const std::string& k) const {
  if (type != Object) return kNull;
  auto it = o.find(k);
  return it == o.end() ? kNull : it->second;
}

const Json& Json::operator[](size_t idx) const {
  if (type != Array || idx >= a.size()) return kNull;
  return a[idx];
}

namespace {

struct Parser {
  const char* p;
  const char* end;
  void ws() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
  void fail() { throw std::runtime_error("JSON invalide"); }
  static void utf8(std::string& out, unsigned cp) {
    if (cp < 0x80) out += (char)cp;
    else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
    else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
  }
  unsigned hex4() {
    if (end - p < 4) fail();
    unsigned v = 0;
    for (int k = 0; k < 4; k++) {
      char c = *p++;
      v <<= 4;
      if (c >= '0' && c <= '9') v |= c - '0';
      else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
      else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
      else fail();
    }
    return v;
  }
  std::string string() {
    std::string out;
    p++;  // "
    while (p < end && *p != '"') {
      char c = *p++;
      if (c != '\\') { out += c; continue; }
      if (p >= end) fail();
      char e = *p++;
      switch (e) {
        case 'n': out += '\n'; break;
        case 't': out += '\t'; break;
        case 'r': out += '\r'; break;
        case 'b': out += '\b'; break;
        case 'f': out += '\f'; break;
        case 'u': {
          unsigned cp = hex4();
          if (cp >= 0xD800 && cp < 0xDC00 && p + 1 < end && p[0] == '\\' && p[1] == 'u') {
            p += 2;
            unsigned lo = hex4();
            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
          }
          utf8(out, cp);
          break;
        }
        default: out += e;
      }
    }
    if (p >= end) fail();
    p++;
    return out;
  }
  Json value() {
    ws();
    if (p >= end) fail();
    Json j;
    char c = *p;
    if (c == '{') {
      j.type = Json::Object;
      p++;
      ws();
      if (*p == '}') { p++; return j; }
      while (true) {
        ws();
        if (*p != '"') fail();
        std::string k = string();
        ws();
        if (*p++ != ':') fail();
        j.o.emplace(std::move(k), value());
        ws();
        if (*p == ',') { p++; continue; }
        if (*p == '}') { p++; break; }
        fail();
      }
    } else if (c == '[') {
      j.type = Json::Array;
      p++;
      ws();
      if (*p == ']') { p++; return j; }
      while (true) {
        j.a.push_back(value());
        ws();
        if (*p == ',') { p++; continue; }
        if (*p == ']') { p++; break; }
        fail();
      }
    } else if (c == '"') {
      j.type = Json::String;
      j.s = string();
    } else if (c == 't') { j.type = Json::Bool; j.b = true; p += 4; }
    else if (c == 'f') { j.type = Json::Bool; j.b = false; p += 5; }
    else if (c == 'n') { p += 4; }
    else if (c == 'N') { j.type = Json::Number; j.n = 0; p += 3; }  // NaN
    else if (c == 'I') { j.type = Json::Number; j.n = 1e300; p += 8; }  // Infinity
    else {
      j.type = Json::Number;
      if (c == '-' && p + 1 < end && p[1] == 'I') { j.n = -1e300; p += 9; return j; }
      char* q;
      j.n = std::strtod(p, &q);
      if (q == p) fail();
      p = q;
    }
    return j;
  }
};

void quote(const std::string& s, std::string& out) {
  out += '"';
  for (char c : s) {
    if (c == '"' || c == '\\') { out += '\\'; out += c; }
    else if ((unsigned char)c < 0x20) { char b[8]; std::snprintf(b, sizeof b, "\\u%04x", (unsigned char)c); out += b; }
    else out += c;
  }
  out += '"';
}

void write(const Json& j, std::string& out) {
  bool first = true;
  switch (j.type) {
    case Json::Null: out += "null"; break;
    case Json::Bool: out += j.b ? "true" : "false"; break;
    case Json::Number: {
      char b[32];
      double v = std::isfinite(j.n) ? j.n : 0;
      if (v == std::floor(v) && std::fabs(v) < 1e15) std::snprintf(b, sizeof b, "%.0f", v);
      else std::snprintf(b, sizeof b, "%.9g", v);
      out += b;
      break;
    }
    case Json::String: quote(j.s, out); break;
    case Json::Array:
      out += '[';
      for (auto& x : j.a) { if (!first) out += ','; first = false; write(x, out); }
      out += ']';
      break;
    case Json::Object:
      out += '{';
      for (auto& kv : j.o) { if (!first) out += ','; first = false; quote(kv.first, out); out += ':'; write(kv.second, out); }
      out += '}';
      break;
  }
}

}  // namespace

std::string Json::dump() const { std::string s; write(*this, s); return s; }

Json Json::parse(const std::string& text) {
  Parser ps{text.data(), text.data() + text.size()};
  return ps.value();
}

}  // namespace reigns
