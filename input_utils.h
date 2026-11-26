#ifndef INPUT_UTILS_H
#define INPUT_UTILS_H

#include <cstddef>
#include <string>

using namespace std;

bool readInt(const string& prompt, int minVal, int maxVal, int& outValue);
bool readDouble(const string& prompt, double minVal, double maxVal, double& outValue);
bool readGeoPointPair(const string& prompt, double& outLon, double& outLat);

size_t utf8Length(const string& str);
string padRightUtf8(const string& str, size_t width);
string padLeftUtf8(const string& str, size_t width);

#endif
