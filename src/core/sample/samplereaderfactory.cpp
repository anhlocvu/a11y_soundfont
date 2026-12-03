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

#include "samplereaderfactory.h"
#include "samplereadersf.h"
#include "samplereaderfile.h"
#include "samplereaderdls.h"
#include "utils.h"

SampleReader *SampleReaderFactory::getSampleReader(const std::string &filename)
{
    if (filename.empty())
        return nullptr;

    std::string ext = Utils::pathFromUtf8(filename).extension().string();
    if (!ext.empty() && ext[0] == '.')
        ext.erase(0, 1);
    ext = Utils::toLowerAscii(ext);

    if (ext == "sf2" || ext == "sf3")
        return new SampleReaderSf(filename);

    if (ext == "dls")
        return new SampleReaderDls(filename);

    return new SampleReaderFile(filename);
}

std::vector<std::string> SampleReaderFactory::getPossibleExtensions()
{
    return {"aif", "aifc", "aiff", "flac", "ogg", "opus", "snd", "wav"};
}
