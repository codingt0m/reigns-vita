#include "core/net.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>

namespace reigns {

NumberFormat NumberFormat::invariant() { return NumberFormat{}; }

NumberFormat NumberFormat::forLanguage(const std::string& l) {
  // Séparateurs de la culture .NET (données CLDR des bibliothèques Mono/Unity) de la langue système.
  NumberFormat nf;
  const char* nbsp = "\xC2\xA0";       // U+00A0
  const char* nnbsp = "\xE2\x80\xAF";  // U+202F
  if (l == "fr") { nf.decimalSep = ","; nf.groupSep = nnbsp; }
  else if (l == "de" || l == "es" || l == "it" || l == "nl" || l == "pt" || l == "tr" || l == "da") { nf.decimalSep = ","; nf.groupSep = "."; }
  else if (l == "pt-BR" || l == "bp" || l == "tu") { nf.decimalSep = ","; nf.groupSep = "."; }  // codes de langue du jeu (portugais du Brésil, turc)
  else if (l == "ru" || l == "pl" || l == "fi" || l == "sv" || l == "no") { nf.decimalSep = ","; nf.groupSep = nbsp; }
  return nf;  // en, ja, ko, zh, … : '.' et ','
}

static NumberFormat g_culture;
void setCurrentCulture(const NumberFormat& nf) { g_culture = nf; }
const NumberFormat& currentCulture() { return g_culture; }

static bool isWs(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; }
static bool match(const std::string& s, size_t& p, const std::string& tok) {
  if (tok.empty() || s.compare(p, tok.size(), tok) != 0) return false;
  p += tok.size();
  return true;
}

// Algorithme de Number.ParseNumber (.NET) restreint aux styles utilisés par le jeu.
static bool parseNumber(const std::string& s, bool allowDecimal, bool allowThousands, bool allowExponent,
                        bool& neg, std::string& intDigits, std::string& fracDigits, int& exponent) {
  const NumberFormat& nf = g_culture;
  size_t p = 0, n = s.size();
  neg = false; exponent = 0;
  while (p < n && isWs(s[p])) p++;
  if (match(s, p, nf.negativeSign)) neg = true;
  else match(s, p, nf.positiveSign);
  bool digits = false, decimal = false;
  while (p < n) {
    char c = s[p];
    if (c >= '0' && c <= '9') {
      digits = true;
      (decimal ? fracDigits : intDigits) += c;
      p++;
    } else if (allowDecimal && !decimal && match(s, p, nf.decimalSep)) {
      decimal = true;
    } else if (allowThousands && digits && !decimal && match(s, p, nf.groupSep)) {
      // séparateur de milliers accepté n'importe où après le premier chiffre
    } else {
      break;
    }
  }
  if (!digits) return false;
  if (allowExponent && p < n && (s[p] == 'e' || s[p] == 'E')) {
    size_t q = p + 1;
    bool eneg = false;
    if (match(s, q, nf.negativeSign)) eneg = true; else match(s, q, nf.positiveSign);
    if (q < n && s[q] >= '0' && s[q] <= '9') {
      long e = 0;
      while (q < n && s[q] >= '0' && s[q] <= '9') { if (e < 100000) e = e * 10 + (s[q] - '0'); q++; }
      exponent = (int)(eneg ? -e : e);
      p = q;
    }
  }
  while (p < n && isWs(s[p])) p++;
  // \0 final accepté par .NET
  while (p < n && s[p] == '\0') p++;
  return p == n;
}

bool tryParseDouble(const std::string& s, double& out) {
  out = 0;
  bool neg; std::string ip, fp; int ex;
  if (!parseNumber(s, true, true, true, neg, ip, fp, ex)) return false;
  std::string canon = (neg ? "-" : "") + (ip.empty() ? "0" : ip) + "." + (fp.empty() ? "0" : fp) + "e" + std::to_string(ex);
  out = std::strtod(canon.c_str(), nullptr);
  return true;
}

bool tryParseFloat(const std::string& s, float& out) {
  double d;
  out = 0;
  if (!tryParseDouble(s, d)) return false;
  out = (float)d;  // dépassement -> ±infini (comportement .NET Core 3+)
  return true;
}

bool tryParseInt(const std::string& s, int& out) {
  out = 0;
  bool neg; std::string ip, fp; int ex;
  if (!parseNumber(s, false, false, false, neg, ip, fp, ex)) return false;
  long long v = 0;
  for (char c : ip) {
    v = v * 10 + (c - '0');
    if (v > 2147483648LL) return false;
  }
  if (neg) v = -v;
  if (v > 2147483647LL || v < -2147483648LL) return false;
  out = (int)v;
  return true;
}

int floatToInt(float f) {
  if (std::isinf(f) && f > 0) return INT32_MIN;
  if (std::isnan(f)) return 0;
  if (f >= 2147483648.0f) return INT32_MAX;
  if (f <= -2147483648.0f) return INT32_MIN;
  return (int)f;
}

std::string intToString(int v) {
  std::string s = std::to_string(v);
  if (v < 0) s = g_culture.negativeSign + s.substr(1);
  return s;
}

std::string floatToString(float f) {
  // Single.ToString() : plus courte représentation qui redonne la même valeur.
  if (std::isnan(f)) return "NaN";
  if (std::isinf(f)) return f > 0 ? "\xE2\x88\x9E" : g_culture.negativeSign + "\xE2\x88\x9E";
  // Single.ToString() (.NET Core 3+) : plus courte représentation exacte ; notation scientifique
  // seulement si l'exposant décimal est < −5 ou >= 15.
  char buf[64];
  int prec = 1;
  for (; prec <= 9; prec++) {
    std::snprintf(buf, sizeof buf, "%.*e", prec - 1, (double)f);
    if ((float)std::strtod(buf, nullptr) == f) break;
  }
  std::string e = buf;
  int ex = std::atoi(e.substr(e.find('e') + 1).c_str());
  std::string s;
  if (ex >= -5 && ex < 15) {
    int dec = prec - 1 - ex;
    std::snprintf(buf, sizeof buf, "%.*f", dec < 0 ? 0 : dec, (double)f);
    s = buf;
  } else {
    std::string mant = e.substr(0, e.find('e'));
    std::string ed = std::to_string(ex < 0 ? -ex : ex);
    while (ed.size() < 2) ed = "0" + ed;
    s = mant + "E" + (ex < 0 ? "-" : "+") + ed;
  }
  std::string out;
  for (char c : s) {
    if (c == '.') out += g_culture.decimalSep;
    else if (c == '-') out += g_culture.negativeSign;
    else out += c;
  }
  return out;
}

std::vector<std::string> split(const std::string& s, char c) {
  std::vector<std::string> v;
  size_t start = 0;
  for (size_t i = 0; i <= s.size(); i++) {
    if (i == s.size() || s[i] == c) {
      v.push_back(s.substr(start, i - start));
      start = i + 1;
    }
  }
  return v;
}

std::vector<std::string> splitRemoveEmpty(const std::string& s, const std::string& sep) {
  std::vector<std::string> v;
  size_t start = 0;
  while (true) {
    size_t p = s.find(sep, start);
    std::string part = s.substr(start, p == std::string::npos ? std::string::npos : p - start);
    if (!part.empty()) v.push_back(part);
    if (p == std::string::npos) break;
    start = p + sep.size();
  }
  return v;
}

std::string replaceAll(const std::string& s, const std::string& from, const std::string& to) {
  if (from.empty()) return s;
  std::string out;
  size_t start = 0;
  while (true) {
    size_t p = s.find(from, start);
    if (p == std::string::npos) { out += s.substr(start); break; }
    out += s.substr(start, p - start);
    out += to;
    start = p + from.size();
  }
  return out;
}

bool contains(const std::string& s, const std::string& sub) { return s.find(sub) != std::string::npos; }
bool startsWith(const std::string& s, const std::string& p) { return s.compare(0, p.size(), p) == 0; }

// Indices en unités UTF-16 : les opérations du jeu (Substring de quelques caractères ASCII en tête
// ou en fin de chaîne) se font sur des clés ASCII ; on convertit tout de même proprement.
static std::vector<size_t> utf16Offsets(const std::string& s) {
  std::vector<size_t> off;  // off[k] = octet de début de l'unité UTF-16 k ; dernier = s.size()
  size_t i = 0;
  while (i < s.size()) {
    unsigned char c = (unsigned char)s[i];
    int len = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : 4;
    off.push_back(i);
    if (len == 4) off.push_back(i);  // paire de substitution : deux unités
    i += len;
  }
  off.push_back(s.size());
  return off;
}

int netLength(const std::string& s) { return (int)utf16Offsets(s).size() - 1; }

std::string substr(const std::string& s, int start, int len) {
  auto off = utf16Offsets(s);
  int n = (int)off.size() - 1;
  if (start < 0 || len < 0 || start + len > n) throw std::out_of_range("Substring");
  return s.substr(off[start], off[start + len] - off[start]);
}
std::string substr(const std::string& s, int start) { return substr(s, start, netLength(s) - start); }

static std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && isWs(s[a])) a++;
  while (b > a && isWs(s[b - 1])) b--;
  return s.substr(a, b - a);
}

bool enumParse(const std::vector<std::string>& names, const std::string& s, int& out) {
  std::string t = trim(s);
  if (t.empty()) return false;
  if ((t[0] >= '0' && t[0] <= '9') || t[0] == '-' || t[0] == '+') {
    // Enum.Parse accepte une valeur numérique (invariante)
    NumberFormat saved = g_culture;
    g_culture = NumberFormat::invariant();
    bool ok = tryParseInt(t, out);
    g_culture = saved;
    return ok;
  }
  int v = 0;
  for (const std::string& part : split(t, ',')) {
    std::string name = trim(part);
    bool found = false;
    for (size_t i = 0; i < names.size(); i++)
      if (names[i] == name) { v |= (int)i; found = true; break; }
    if (!found) return false;
  }
  out = v;
  return true;
}

void UnityRandom::initState(uint32_t seed) {
  x_ = seed;
  y_ = x_ * 1812433253u + 1u;
  z_ = y_ * 1812433253u + 1u;
  w_ = z_ * 1812433253u + 1u;
}

uint32_t UnityRandom::nextU32() {
  uint32_t t = x_ ^ (x_ << 11);
  x_ = y_; y_ = z_; z_ = w_;
  w_ = w_ ^ (w_ >> 19) ^ t ^ (t >> 8);
  return w_;
}

float UnityRandom::value01() { return (float)(nextU32() & 0x7FFFFFu) * (1.0f / 8388607.0f); }

int UnityRandom::range(int min, int max) {
  if (min == max) return min;
  if (max > min) return min + (int)(nextU32() % (uint32_t)(max - min));
  return min - (int)(nextU32() % (uint32_t)(min - max));
}

float UnityRandom::range(float min, float max) {
  float t = value01();
  return t * min + (1.0f - t) * max;
}

UnityRandom& globalRandom() {
  static UnityRandom r;
  return r;
}

}  // namespace reigns
