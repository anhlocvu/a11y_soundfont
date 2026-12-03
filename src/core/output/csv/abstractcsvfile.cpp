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
**             Date: 01.01.2013                                           **
***************************************************************************/

#include "abstractcsvfile.h"
#include "utils.h"

namespace {

std::string joinCsv(const std::vector<std::string> &items)
{
    std::string result;
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (i > 0)
            result += ',';
        result += items[i];
    }
    return result;
}

} // namespace

AbstractCsvFile::AbstractCsvFile(const std::string &filePath) :
    _filePath(filePath)
{
}

AbstractCsvFile::~AbstractCsvFile()
{
    if (_stream.is_open())
    {
        _stream.flush();
        _stream.close();
    }
}

bool AbstractCsvFile::writeLine(const std::vector<std::string> &elements)
{
    // Possibly start the file with the header
    if (!_stream.is_open())
    {
        _stream.open(Utils::pathFromUtf8(_filePath), std::ios::binary | std::ios::trunc);
        if (!_stream.is_open())
        {
            _error = "cannot create file \"" + _filePath + "\"";
            return false;
        }
        _stream << joinCsv(getHeaders()) << "\n";
    }

    _stream << joinCsv(elements) << "\n";
    return _stream.good();
}
