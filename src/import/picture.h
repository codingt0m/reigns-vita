// Images : textures Unity (RGB24, RGBA32, ETC2) décodées en RGBA, et écriture en PNG.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace reigns {

struct Picture { int w = 0, h = 0; std::vector<uint8_t> rgba; };  // première ligne en haut

Picture decodeTexture(const std::string& data, int w, int h, int format);
Picture crop(const Picture& p, int x, int y, int w, int h);
std::string encodePng(const Picture& p);
Picture decodePng(const std::string& data);  // image vide si elle est illisible
// PNG à palette : couleurs RGB, puis lignes d'indices précédées chacune d'un octet nul
std::string indexedPng(int w, int h, const std::string& palette, const std::string& rows);

}  // namespace reigns
