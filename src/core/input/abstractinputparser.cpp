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

#include "abstractinputparser.h"
#include <filesystem>
#include "basetypes.h"
#include "soundfontmanager.h"
#include "coresettings.h"
#include "utils.h"

AbstractInputParser::AbstractInputParser() :
    _sm(nullptr),
    _fileName(""),
    _isSuccess(false),
    _error("not processed yet"),
    _sf2Index(-1),
    _isTemporary(false)
{
}

AbstractInputParser::~AbstractInputParser()
{
    if (_worker.joinable())
        _worker.join();
}

void AbstractInputParser::initialize(const std::string &fileName, SoundfontManager * sm)
{
    _fileName = fileName;
    _sm = sm;
}

void AbstractInputParser::process(bool async)
{
    if (async)
    {
        if (_worker.joinable())
            _worker.join();
        _worker = std::thread([this]() {
            processAsync();
            if (_onFinished)
                _onFinished();
        });
    }
    else
    {
        processAsync();
        if (_onFinished)
            _onFinished();
    }
}

void AbstractInputParser::processAsync()
{
    // Check that the file is not already open
    if (!_fileName.empty())
    {
        EltID idSf2(elementSf2);
        for (int i : _sm->getSiblings(idSf2))
        {
            if (_sm->isTemporary(i))
                continue;

            if (_sm->getQstr(EltID(elementSf2, i), champ_filenameInitial) == _fileName)
            {
                _isSuccess = false;
                _error = "This file is already open.";
                return;
            }
        }
    }

    // Parse the file
    std::string tempFilePath;
    this->processInternal(_fileName, _sm, _isSuccess, _error, _sf2Index, tempFilePath);

    // Temporary soundfont, even if the process failed (it is then deleted by the caller)
    if (_isTemporary && _sf2Index != -1)
        _sm->setTemporary(_sf2Index, true);

    if (_isSuccess)
    {
        // Keep a track of the files
        EltID id(elementSf2, _sf2Index);
        _sm->set(id, champ_filenameInitial, _fileName);
        _sm->set(id, champ_filenameForData, tempFilePath.empty() ? _fileName : tempFilePath);

        // Possibly load all samples
        if (CoreSettings::loadAllSamples && !_isTemporary)
            _sm->loadAllSamples(_sf2Index);
    }
    else if (!tempFilePath.empty())
        std::filesystem::remove(Utils::pathFromUtf8(tempFilePath));

    // The operations are not stored in the action manager
    _sm->clearNewEditing();
    if (!_isTemporary && _isSuccess && _sf2Index >= 0)
        _sm->emitNewSoundfontLoaded(_sf2Index);
}
