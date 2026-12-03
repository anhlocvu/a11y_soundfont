/***************************************************************************
**                                                                        **
**  Polyphone, a soundfont editor                                         **
**  Copyright (C) 2013-2026 Davy Triponney                                **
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

#ifndef SF2FILESOURCE_H
#define SF2FILESOURCE_H

#include <cstdint>
#include <fstream>
#include "sf2reader.h"

/// Bytes of a file opened by the editor, read by Sf2Reader
class Sf2FileSource : public Sf2Reader::Source
{
public:
    explicit Sf2FileSource(std::ifstream &file, uint64_t length)
        : _file(file), _length(length) {}

    uint64_t getLength() override { return _length; }

    bool readAt(uint64_t position, void *data, uint64_t size) override
    {
        if (position > _length || size > _length - position)
            return false;
        if (size == 0)
            return true;
        _file.clear();
        _file.seekg(static_cast<std::streamoff>(position), std::ios::beg);
        if (!_file)
            return false;
        _file.read(static_cast<char *>(data), static_cast<std::streamsize>(size));
        return static_cast<uint64_t>(_file.gcount()) == size;
    }

private:
    std::ifstream &_file;
    uint64_t _length;
};

#endif // SF2FILESOURCE_H
