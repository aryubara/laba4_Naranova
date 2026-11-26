#include "input_utils.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>

using namespace std;

namespace {
//находит 1 и последн символ и возвращает без пробелов по краям(защита для кириллицы)
string trimWhitespace(const string& s) {
    size_t first = 0;
    while (first < s.size() && isspace(static_cast<unsigned char>(s[first]))) {
        ++first;
    }
    size_t last = s.size();
    while (last > first && isspace(static_cast<unsigned char>(s[last - 1]))) {
        --last;
    }
    return s.substr(first, last - first);
}
//проверка на корректн ввод числа
bool parseStrictInt(const string& token, int& value) {
    if (token.empty()) { //пуст строка
        return false;
    }
    size_t idx = 0;
    if (token[0] == '+' || token[0] == '-') { // + - пропускаем
        idx = 1;
    }
    if (idx == token.size()) {
        return false; // ессли только = - не число
    }
    //проверка всей строки что там только числа
    for (size_t i = idx; i < token.size(); ++i) {
        if (!isdigit(static_cast<unsigned char>(token[i]))) {
            return false;
        }
    }

    try {
        size_t processed = 0; //кол успешн обр цифр
        int parsed = stoi(token, &processed, 10); // в int по основанию 10
        if (processed != token.size()) {
            return false;
        }
        value = parsed;
        return true;
    } catch (const out_of_range&) {
        return false;
    } catch (const invalid_argument&) {
        return false;
    }
}

bool parseStrictDouble(const string& rawToken, double& value) {
    if (rawToken.empty()) {
        return false;
    }
    string token = rawToken;
    size_t commaCount = static_cast<size_t>(count(token.begin(), token.end(), ','));
    size_t dotCount = static_cast<size_t>(count(token.begin(), token.end(), '.'));
    if (commaCount == 1 && dotCount == 0) {
        replace(token.begin(), token.end(), ',', '.');
    } else if (commaCount > 0) {
        return false;
    }

    for (char ch : token) {
        unsigned char uch = static_cast<unsigned char>(ch);
        if (!(isdigit(uch) || ch == '.' || ch == '+' || ch == '-' || ch == 'e' || ch == 'E')) {
            return false;
        }
    }

    errno = 0;
    char* endPtr = nullptr;
    double parsed = strtod(token.c_str(), &endPtr);
    if (errno == ERANGE || endPtr != token.c_str() + token.size() || !isfinite(parsed)) {
        return false;
    }
    value = parsed;
    return true;
}

} // namespace

bool readInt(const string& prompt, int minVal, int maxVal, int& outValue) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) {
            return false;
        }

        string trimmed = trimWhitespace(line);
        int val = 0;
        if (!parseStrictInt(trimmed, val)) {
            cout << "Ошибка ввода: введите целое число от " << minVal << " до " << maxVal << ".\n";
            continue;
        }
        if (val < minVal || val > maxVal) {
            cout << "Ошибка диапазона: допустимы значения от " << minVal << " до " << maxVal << ".\n";
            continue;
        }

        outValue = val;
        return true;
    }
}

bool readDouble(const string& prompt, double minVal, double maxVal, double& outValue) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) {
            return false;
        }

        string trimmed = trimWhitespace(line);
        double val = 0.0;
        if (!parseStrictDouble(trimmed, val)) {
            cout << "Ошибка ввода: введите вещественное число от " << minVal << " до " << maxVal << ".\n";
            continue;
        }
        if (val < minVal || val > maxVal) {
            cout << "Ошибка диапазона: допустимы значения от " << minVal << " до " << maxVal << ".\n";
            continue;
        }

        outValue = val;
        return true;
    }
}

bool readGeoPointPair(const string& prompt, double& outLon, double& outLat) {
    while (true) {
        cout << prompt;
        string line;
        if (!getline(cin, line)) {
            return false;
        }

        istringstream iss(line);
        string tokLon, tokLat, extra;
        if (!(iss >> tokLon >> tokLat) || (iss >> extra)) {
            cout << "Ошибка ввода: введите ровно два числа через пробел (долгота широта).\n";
            continue;
        }

        double lon = 0.0;
        double lat = 0.0;
        if (!parseStrictDouble(tokLon, lon) || !parseStrictDouble(tokLat, lat)) {
            cout << "Ошибка ввода: координаты должны быть конечными числами.\n";
            continue;
        }
        if (lon < -180.0 || lon > 180.0 || lat < -90.0 || lat > 90.0) {
            cout << "Ошибка диапазона: долгота должна быть в [-180; 180], широта в [-90; 90].\n";
            continue;
        }

        outLon = lon;
        outLat = lat;
        return true;
    }
}

size_t utf8Length(const string& str) {
    size_t len = 0;
    for (unsigned char c : str) {
        if ((c & 0xC0) != 0x80) {
            ++len;
        }
    }
    return len;
}

string padRightUtf8(const string& str, size_t width) {
    size_t len = utf8Length(str);
    if (len >= width) {
        return str;
    }
    return str + string(width - len, ' ');
}

string padLeftUtf8(const string& str, size_t width) {
    size_t len = utf8Length(str);
    if (len >= width) {
        return str;
    }
    return string(width - len, ' ') + str;
}
