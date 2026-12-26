// Reproduction des fonctions .NET / Unity dont dépend la logique du jeu.
// Toutes les règles de jeu passent par ces fonctions pour garder exactement la même sémantique
// (analyse des nombres selon la culture de l'appareil, découpage des chaînes, Enum.Parse...).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace reigns {

// Séparateurs de la culture courante (NumberFormatInfo).
struct NumberFormat {
  std::string decimalSep = ".";
  std::string groupSep = ",";
  std::string negativeSign = "-";
  std::string positiveSign = "+";
  static NumberFormat invariant();
  static NumberFormat forLanguage(const std::string& isoLang);  // "en", "fr", "de"... (langue système)
};

void setCurrentCulture(const NumberFormat& nf);
const NumberFormat& currentCulture();

// float.TryParse(s, out f) / double.TryParse : NumberStyles.Float | AllowThousands, culture courante.
bool tryParseDouble(const std::string& s, double& out);
bool tryParseFloat(const std::string& s, float& out);
// int.TryParse(s, out i) : NumberStyles.Integer.
bool tryParseInt(const std::string& s, int& out);

// (int)f en C# : troncature, infini -> int.MinValue.
int floatToInt(float f);
// Single.ToString() / Int32.ToString() (culture courante).
std::string floatToString(float f);
std::string intToString(int v);

// String.Split(char) sans retrait des entrées vides.
std::vector<std::string> split(const std::string& s, char c);
// String.Split(string[] {sep}, StringSplitOptions.RemoveEmptyEntries).
std::vector<std::string> splitRemoveEmpty(const std::string& s, const std::string& sep);
// String.Replace(old, new) (old non vide).
std::string replaceAll(const std::string& s, const std::string& from, const std::string& to);
bool contains(const std::string& s, const std::string& sub);
bool startsWith(const std::string& s, const std::string& prefix);
// String.Substring(start, len) / (start) ; lève std::out_of_range hors de la chaîne.
std::string substr(const std::string& s, int start, int len);
std::string substr(const std::string& s, int start);
// Longueur d'une chaîne .NET (unités UTF-16) — utilisée pour les tests de longueur.
int netLength(const std::string& utf8);

// Enum.Parse(typeof(T), s) : noms sensibles à la casse, valeurs numériques acceptées,
// listes « a, b » combinées par OU. Renvoie false là où .NET lèverait une exception.
bool enumParse(const std::vector<std::string>& names, const std::string& s, int& out);

// UnityEngine.Random (xorshift128). Range(int,int) : borne haute exclue. Range(float,float) : incluse.
class UnityRandom {
 public:
  explicit UnityRandom(uint32_t seed = 0x12345678u) { initState(seed); }
  void initState(uint32_t seed);
  uint32_t nextU32();
  float value01();               // Random.value, [0,1]
  int range(int min, int max);   // Random.Range(int, int)
  float range(float min, float max);
 private:
  uint32_t x_, y_, z_, w_;
};
UnityRandom& globalRandom();

}  // namespace reigns
