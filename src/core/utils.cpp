/***************************************************************************
**                                                                        **
**  Polyphone, a soundfont editor                                         **
**  Copyright (C) 2013-2024 Davy Triponney                                **
**                                                                        **
**  This program is free software: you can redistribute it and/or modify  **
**  it under the terms of the GNU General Public License as published by  **
**  the Free Software Foundation, either version 3 of the License, or     **
**  (at your option) any later version.                                   **
**                                                                        **
**  This program is distributed in the hope that it will be useful,       **
**  but WITHOUT ANY WARRANTY; without even the implied warranty of        **
**  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the          **
**  GNU General Public License for more details.                          **
**                                                                        **
**  You should have received a copy of the GNU General Public License     **
**  along with this program. If not, see http://www.gnu.org/licenses/.    **
**                                                                        **
****************************************************************************
**           Author: Davy Triponney                                       **
**  Website/Contact: https://www.polyphone.io                             **
**             Date: 19.09.2016                                           **
***************************************************************************/

#include "utils.h"
#include "samplefilereader.h"
#include "sf2reader.h"
#include "synthmath.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <regex>
#include <unordered_map>

float Utils::s_floatConversionCoef = 1.0f / 8388607.5f;

void Utils::prepareStaticVariables()
{
    s_floatConversionCoef = 1.0f / 8388607.5f; // (0.5f + 0x7FFFFF)
}

namespace
{
std::vector<uint32_t> decodeUtf8(const std::string &s)
{
    std::vector<uint32_t> cps;
    const size_t n = s.size();
    size_t i = 0;
    while (i < n)
    {
        uint8_t c = static_cast<uint8_t>(s[i]);
        if (c < 0x80)
        {
            cps.push_back(c);
            ++i;
        }
        else if ((c >> 5) == 0x6 && i + 1 < n)
        {
            uint32_t cp = ((c & 0x1F) << 6) | (static_cast<uint8_t>(s[i + 1]) & 0x3F);
            cps.push_back(cp);
            i += 2;
        }
        else if ((c >> 4) == 0xE && i + 2 < n)
        {
            uint32_t cp = ((c & 0x0F) << 12) |
                          ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 2]) & 0x3F);
            cps.push_back(cp);
            i += 3;
        }
        else if ((c >> 3) == 0x1E && i + 3 < n)
        {
            uint32_t cp = ((c & 0x07) << 18) |
                          ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 12) |
                          ((static_cast<uint8_t>(s[i + 2]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 3]) & 0x3F);
            cps.push_back(cp);
            i += 4;
        }
        else
        {
            cps.push_back(c);
            ++i;
        }
    }
    return cps;
}

void appendUtf8(std::string &out, uint32_t cp)
{
    if (cp < 0x80)
    {
        out.push_back(static_cast<char>(cp));
    }
    else if (cp < 0x800)
    {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    else if (cp < 0x10000)
    {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
    else
    {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

struct DiacriticEntry
{
    uint32_t cp;
    const char *ascii;
};

const std::unordered_map<uint32_t, const char *> &diacriticMap()
{
    static const std::unordered_map<uint32_t, const char *> map = {
        {0x0160, "S"}, {0x0152, "OE"}, {0x017D, "Z"}, {0x0161, "s"}, {0x0153, "oe"}, {0x017E, "z"},
        {0x0178, "Y"}, {0x00A5, "Y"}, {0x00B5, "u"},
        {0x00C0, "A"}, {0x00C1, "A"}, {0x00C2, "A"}, {0x00C3, "A"}, {0x00C4, "A"}, {0x00C5, "A"}, {0x00C6, "AE"},
        {0x00C7, "C"}, {0x00C8, "E"}, {0x00C9, "E"}, {0x00CA, "E"}, {0x00CB, "E"},
        {0x00CC, "I"}, {0x00CD, "I"}, {0x00CE, "I"}, {0x00CF, "I"}, {0x00D0, "D"}, {0x00D1, "N"},
        {0x00D2, "O"}, {0x00D3, "O"}, {0x00D4, "O"}, {0x00D5, "O"}, {0x00D6, "O"}, {0x00D8, "O"},
        {0x00D9, "U"}, {0x00DA, "U"}, {0x00DB, "U"}, {0x00DC, "U"}, {0x00DD, "Y"}, {0x00DF, "ss"},
        {0x00E0, "a"}, {0x00E1, "a"}, {0x00E2, "a"}, {0x00E3, "a"}, {0x00E4, "a"}, {0x00E5, "a"}, {0x00E6, "ae"},
        {0x00E7, "c"}, {0x00E8, "e"}, {0x00E9, "e"}, {0x00EA, "e"}, {0x00EB, "e"},
        {0x00EC, "i"}, {0x00ED, "i"}, {0x00EE, "i"}, {0x00EF, "i"}, {0x00F0, "d"}, {0x00F1, "n"},
        {0x00F2, "o"}, {0x00F3, "o"}, {0x00F4, "o"}, {0x00F5, "o"}, {0x00F6, "o"}, {0x00F8, "o"},
        {0x00F9, "u"}, {0x00FA, "u"}, {0x00FB, "u"}, {0x00FC, "u"}, {0x00FD, "y"}, {0x00FF, "y"}
    };
    return map;
}

bool isWhitespaceCp(uint32_t cp)
{
    return cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r' || cp == '\f' || cp == '\v' || cp == 0x00A0;
}

bool isDigitCp(uint32_t cp)
{
    return cp >= '0' && cp <= '9';
}

bool isPunctOrSymbol(uint32_t cp)
{
    return (cp >= 0x21 && cp <= 0x2F) || (cp >= 0x3A && cp <= 0x40) ||
           (cp >= 0x5B && cp <= 0x60) || (cp >= 0x7B && cp <= 0x7E);
}

int charGroupRank(uint32_t cp)
{
    if (isWhitespaceCp(cp))
        return 1;
    if (isPunctOrSymbol(cp))
        return 2;
    if (isDigitCp(cp))
        return 3;
    return 4;
}

std::string stripAccentLower(const std::string &utf8)
{
    std::string out = Utils::removeAccents(utf8);
    for (char &c : out)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}
} // namespace

int Utils::naturalOrder(const std::string &a, const std::string &b)
{
    if (a == b)
        return 0;

    const std::string aFold = stripAccentLower(a);
    const std::string bFold = stripAccentLower(b);
    const auto cpsA = decodeUtf8(aFold);
    const auto cpsB = decodeUtf8(bFold);

    size_t ia = 0, ib = 0;
    int zeroDiff = 0;
    while (ia < cpsA.size() && ib < cpsB.size())
    {
        const uint32_t ca = cpsA[ia];
        const uint32_t cb = cpsB[ib];
        const int ga = charGroupRank(ca);
        const int gb = charGroupRank(cb);
        if (ga != gb)
            return ga < gb ? -1 : 1;

        if (ga == 3) // Numeric sequences
        {
            size_t za = 0, zb = 0;
            while (ia < cpsA.size() && cpsA[ia] == '0') { ++za; ++ia; }
            while (ib < cpsB.size() && cpsB[ib] == '0') { ++zb; ++ib; }

            size_t daStart = ia;
            while (ia < cpsA.size() && isDigitCp(cpsA[ia])) ++ia;
            size_t dbStart = ib;
            while (ib < cpsB.size() && isDigitCp(cpsB[ib])) ++ib;

            const size_t lenA = ia - daStart;
            const size_t lenB = ib - dbStart;
            if (lenA != lenB)
                return lenA < lenB ? -1 : 1;
            for (size_t k = 0; k < lenA; ++k)
            {
                if (cpsA[daStart + k] != cpsB[dbStart + k])
                    return cpsA[daStart + k] < cpsB[dbStart + k] ? -1 : 1;
            }
            if (zeroDiff == 0 && za != zb)
                zeroDiff = (za > zb) ? -1 : 1; // More leading zeros first ("01" < "1")
        }
        else
        {
            if (ca != cb)
                return ca < cb ? -1 : 1;
            ++ia;
            ++ib;
        }
    }

    if (ia != cpsA.size() || ib != cpsB.size())
        return (ia < cpsA.size()) ? 1 : -1;

    if (zeroDiff != 0)
        return zeroDiff;

    return a < b ? -1 : 1;
}

std::string Utils::removeAccents(const std::string &s)
{
    const auto &map = diacriticMap();
    const auto cps = decodeUtf8(s);
    std::string out;
    out.reserve(s.size());
    for (uint32_t cp : cps)
    {
        auto it = map.find(cp);
        if (it != map.end())
            out.append(it->second);
        else
            appendUtf8(out, cp);
    }
    return out;
}

std::string Utils::simplifySpaces(const std::string &s)
{
    std::string out;
    out.reserve(s.size());
    bool inSpace = false;
    for (unsigned char ch : s)
    {
        if (std::isspace(ch))
        {
            if (!out.empty() && !inSpace)
                out.push_back(' ');
            inSpace = true;
        }
        else
        {
            out.push_back(static_cast<char>(ch));
            inSpace = false;
        }
    }
    if (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

std::string Utils::trim(const std::string &s)
{
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
        ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
        --end;
    return s.substr(start, end - start);
}

std::string Utils::commonPart(std::vector<std::string> list)
{
    if (list.empty())
        return "";

    std::string common = removeSuffix(list.front());
    for (size_t i = 1; i < list.size(); ++i)
    {
        const std::string other = removeSuffix(list[i]);
        size_t len = 0;
        while (len < common.size() && len < other.size() && common[len] == other[len])
            ++len;
        common.resize(len);
    }

    common = trim(common);
    if (!common.empty() && common.back() == '-')
        common.pop_back();
    return trim(common);
}

std::string Utils::removeSuffix(const std::string &txt)
{
    static const std::regex reg1("-[0-9]{2}$");
    static const std::regex reg2(" [0-9]{3}$");
    static const std::regex reg3(" [0-9]{3}[LR]$");
    if (txt.size() >= 3 && std::regex_search(txt.substr(txt.size() - 3), reg1))
        return txt.substr(0, txt.size() - 3);
    if (txt.size() >= 4 && std::regex_search(txt.substr(txt.size() - 4), reg2))
        return txt.substr(0, txt.size() - 4);
    if (txt.size() >= 5 && std::regex_search(txt.substr(txt.size() - 5), reg3))
        return txt.substr(0, txt.size() - 5);
    return txt;
}

int8_t Utils::round8(double value)
{
    return SynthMath::round8(value);
}

int16_t Utils::round16(double value)
{
    return SynthMath::round16(value);
}

int32_t Utils::round32(double value)
{
    return SynthMath::round32(value);
}

double Utils::roundSignificant(double value, int significantDigits)
{
    if (value == 0.0 || !std::isfinite(value))
        return 0.0;
    const double magnitude = std::pow(10.0, significantDigits - 1 - static_cast<int>(std::floor(std::log10(std::fabs(value)))));
    return std::round(value * magnitude) / magnitude;
}

int32_t Utils::floatToInt24(float f)
{
    return SampleFileReader::floatToInt24(f);
}

float Utils::int24ToFloat(int32_t i)
{
    const float result = (0.5f + static_cast<float>(i)) * s_floatConversionCoef;
    if (result > 1.0f)
        return 1.0f;
    if (result < -1.0f)
        return -1.0f;
    return result;
}

std::string Utils::fixFilePath(std::string filePath)
{
    std::replace(filePath.begin(), filePath.end(), '\\', '/');
    if (filePath.rfind("file://", 0) == 0)
        filePath.erase(0, 7);
#ifdef _WIN32
    if (filePath.size() > 2 && filePath[0] == '/' && filePath[1] != '/')
        filePath.erase(0, 1);
#endif
    return filePath;
}

std::string Utils::removeForbiddenFilePathCharacters(const std::string &str)
{
    static const std::regex forbidden("[`~*|:<>«»?/{}\"\\\\]");
    return std::regex_replace(str, forbidden, "_");
}

std::filesystem::path Utils::pathFromUtf8(const std::string &utf8)
{
#if defined(__cpp_char8_t)
    return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
#else
    return std::filesystem::u8path(utf8);
#endif
}

std::string Utils::pathToUtf8(const std::filesystem::path &path)
{
#if defined(__cpp_char8_t)
    const std::u8string u8 = path.u8string();
    return std::string(u8.begin(), u8.end());
#else
    return path.u8string();
#endif
}

std::string Utils::toLowerAscii(std::string s)
{
    for (char &c : s)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool Utils::isValidUtf8(const char *data, size_t size)
{
    return Sf2Reader::isValidUtf8(data, size);
}

std::string Utils::getFormattedSize(int64_t bytes)
{
    char buf[64] = {};
    if (bytes < 1024)
        std::snprintf(buf, sizeof(buf), "%lld bytes", static_cast<long long>(bytes));
    else if (bytes < 1024LL * 1024)
        std::snprintf(buf, sizeof(buf), "%.2f KB", static_cast<double>(bytes) / 1024.0);
    else if (bytes < 1024LL * 1024 * 1024)
        std::snprintf(buf, sizeof(buf), "%.2f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    else
        std::snprintf(buf, sizeof(buf), "%.2f GB", static_cast<double>(bytes) / (1024.0 * 1024.0 * 1024.0));
    return std::string(buf);
}
