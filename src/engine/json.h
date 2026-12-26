// Lecture et écriture JSON minimales.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace reigns {

class Json {
 public:
  enum Type { Null, Bool, Number, String, Array, Object };
  Type type = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<Json> a;
  std::map<std::string, Json> o;

  static Json parse(const std::string& text);
  std::string dump() const;

  bool isNull() const { return type == Null; }
  const Json& operator[](const std::string& k) const;
  const Json& operator[](size_t i) const;
  bool has(const std::string& k) const { return type == Object && o.count(k) != 0; }
  size_t size() const { return type == Array ? a.size() : type == Object ? o.size() : 0; }
  float f(float def = 0) const { return type == Number ? (float)n : (type == Bool ? (b ? 1.0f : 0.0f) : def); }
  int i(int def = 0) const { return type == Number ? (int)n : (type == Bool ? (b ? 1 : 0) : def); }
  bool flag(bool def = false) const { return type == Bool ? b : (type == Number ? n != 0 : def); }
  const std::string& str() const { return s; }
};

}  // namespace reigns
