/***************************************************************************
**                                                                        **
**  Polyphone, a soundfont editor                                         **
**  Copyright (C) 2014-2018 Davy Triponney                                **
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

#include "sfarkfilemanager.h"
#include "utils.h"
#include <filesystem>

namespace fs = std::filesystem;

SfArkFileManager::SfArkFileManager() :
    _maxFileHandler(0)
{}

SfArkFileManager::~SfArkFileManager()
{
    clearData();
}

// Return file handler if success, otherwise -1
int SfArkFileManager::openReadOnly(const char * name)
{
    std::string nameStr = name ? std::string(name) : std::string();
    auto it = _mapName.find(nameStr);
    if (it != _mapName.end())
        return it->second;

    std::fstream * file = new std::fstream(Utils::pathFromUtf8(nameStr), std::ios::binary | std::ios::in);
    if (file->is_open())
    {
        int handler = _maxFileHandler++;
        _mapName[nameStr] = handler;
        _mapFile[handler] = file;
        return handler;
    }

    delete file;
    return -1;
}

// Return file handler
int SfArkFileManager::create(const char *name)
{
    std::string nameStr = name ? std::string(name) : std::string();
    auto it = _mapName.find(nameStr);
    if (it != _mapName.end())
        return it->second;

    std::fstream * file = new std::fstream(Utils::pathFromUtf8(nameStr), std::ios::binary | std::ios::in | std::ios::out | std::ios::trunc);
    if (file->is_open())
    {
        int handler = _maxFileHandler++;
        _mapName[nameStr] = handler;
        _mapFile[handler] = file;
        return handler;
    }

    delete file;
    return -1;
}

void SfArkFileManager::deleteFile(const char * name)
{
    if (!name)
        return;
    std::error_code ec;
    fs::remove(Utils::pathFromUtf8(name), ec);
}

void SfArkFileManager::close(int fileHandler)
{
    auto fileIt = _mapFile.find(fileHandler);
    if (fileIt != _mapFile.end())
    {
        std::fstream * file = fileIt->second;
        _mapFile.erase(fileIt);
        file->close();
        delete file;

        for (auto nameIt = _mapName.begin(); nameIt != _mapName.end(); )
        {
            if (nameIt->second == fileHandler)
                nameIt = _mapName.erase(nameIt);
            else
                ++nameIt;
        }
    }
}

// Return 1 if success, otherwise 0
int SfArkFileManager::setPos(int fileHandler, long offset)
{
    auto fileIt = _mapFile.find(fileHandler);
    if (fileIt != _mapFile.end())
    {
        std::fstream * file = fileIt->second;
        file->clear();
        file->seekg(offset, std::ios::cur);
        file->seekp(0, std::ios::cur);
        return file->good() ? 1 : 0;
    }
    return 0;
}

// Return 1 if success, otherwise 0
int SfArkFileManager::setAbsolutePos(int fileHandler, long pos)
{
    auto fileIt = _mapFile.find(fileHandler);
    if (fileIt != _mapFile.end())
    {
        std::fstream * file = fileIt->second;
        file->clear();
        file->seekg(pos, std::ios::beg);
        file->seekp(pos, std::ios::beg);
        return file->good() ? 1 : 0;
    }
    return 0;
}

// Return the number of bytes read, -1 otherwise
int SfArkFileManager::read(int fileHandler, char * ptr, unsigned int count)
{
    auto fileIt = _mapFile.find(fileHandler);
    if (fileIt != _mapFile.end())
    {
        std::fstream * file = fileIt->second;
        file->clear();
        file->read(ptr, static_cast<std::streamsize>(count));
        return static_cast<int>(file->gcount());
    }
    return -1;
}

// Return the number of bytes written, -1 otherwise
int SfArkFileManager::write(int fileHandler, const char *ptr, unsigned int count)
{
    auto fileIt = _mapFile.find(fileHandler);
    if (fileIt != _mapFile.end())
    {
        std::fstream * file = fileIt->second;
        file->clear();
        file->write(ptr, static_cast<std::streamsize>(count));
        return file->good() ? static_cast<int>(count) : -1;
    }
    return -1;
}

void SfArkFileManager::clearData()
{
    _maxFileHandler = 0;
    _mapName.clear();

    for (auto &kv : _mapFile)
    {
        kv.second->close();
        delete kv.second;
    }
    _mapFile.clear();
}
