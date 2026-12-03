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

#ifndef UTILS_H
#define UTILS_H

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

class Utils
{
public:
    static void prepareStaticVariables();

    /// Natural comparison of two UTF-8 strings (-1: a < b, 0: equal, 1: a > b)
    static int naturalOrder(const std::string &a, const std::string &b);

    /// Remove common Latin diacritics from a UTF-8 string
    static std::string removeAccents(const std::string &s);

    /// Collapse consecutive whitespace to single spaces and trim
    static std::string simplifySpaces(const std::string &s);

    /// Return common prefix across strings (stripping trailing numbering suffixes)
    static std::string commonPart(std::vector<std::string> list);

    /// Conversion functions
    static int8_t round8(double value);
    static int16_t round16(double value);
    static int32_t round32(double value);
    static double roundSignificant(double value, int significantDigits = 4);
    static int32_t floatToInt24(float f);
    static float int24ToFloat(int32_t i);

    static std::string fixFilePath(std::string filePath);
    static std::string removeForbiddenFilePathCharacters(const std::string &str);
    static std::filesystem::path pathFromUtf8(const std::string &utf8);
    static std::string pathToUtf8(const std::filesystem::path &path);
    static std::string toLowerAscii(std::string s);
    static std::string trim(const std::string &s);

    static bool isValidUtf8(const char *data, size_t size);
    static std::string getFormattedSize(int64_t bytes);

private:
    static std::string removeSuffix(const std::string &txt);
    static float s_floatConversionCoef;
};

#endif // UTILS_H
