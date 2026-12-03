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

#include "inputfactory.h"
#include "soundfontmanager.h"
#include "abstractinputparser.h"
#include "abstractinput.h"
#include "utils.h"
#include "sf/inputsf.h"
#include "sfz/inputsfz.h"
#include "sfark/inputsfark.h"
#include "dls/inputdls.h"
#include "grandorgue/inputgrandorgue.h"
#include "not_supported/inputparsernotsupported.h"
#include "empty/inputparserempty.h"

namespace
{
std::string getFileExtensionLower(const std::string &fileName)
{
    std::string ext = Utils::pathFromUtf8(fileName).extension().u8string();
    if (!ext.empty() && ext[0] == '.')
        ext.erase(0, 1);
    return Utils::toLowerAscii(std::move(ext));
}
} // namespace

InputFactory * InputFactory::s_instance = nullptr;

InputFactory::InputFactory()
{
    _inputs.push_back(new InputSf());
    _inputs.push_back(new InputSfz());
    _inputs.push_back(new InputSfArk());
    _inputs.push_back(new InputDls());
    _inputs.push_back(new InputGrandOrgue());

    for (AbstractInput * input : _inputs)
    {
        for (const std::string &extension : input->getInputExtensions())
            _mapToInput[Utils::toLowerAscii(extension)] = input;
    }
}

void InputFactory::clear()
{
    if (s_instance == nullptr)
        return;
    delete s_instance;
    s_instance = nullptr;
}

InputFactory::~InputFactory()
{
    _mapToInput.clear();
    for (AbstractInput * input : _inputs)
        delete input;
    _inputs.clear();
}

AbstractInputParser * InputFactory::getInput(const std::string &fileName)
{
    if (s_instance == nullptr)
        s_instance = new InputFactory();

    AbstractInputParser * input = nullptr;

    if (fileName.empty())
    {
        input = new InputParserEmpty();
    }
    else
    {
        const std::string extension = getFileExtensionLower(fileName);
        if (s_instance->_mapToInput.count(extension) > 0)
            input = s_instance->_mapToInput[extension]->getParser(fileName);
    }
    if (input == nullptr)
        input = new InputParserNotSupported();
    input->initialize(fileName, SoundfontManager::getInstance());

    return input;
}

bool InputFactory::isSuffixSupported(const std::string &suffix)
{
    if (s_instance == nullptr)
        s_instance = new InputFactory();
    return s_instance->_mapToInput.count(Utils::toLowerAscii(suffix)) > 0;
}

std::string InputFactory::getFileFilter()
{
    if (s_instance == nullptr)
        s_instance = new InputFactory();

    std::string allExts;
    std::string typeFilters;
    for (AbstractInput * input : s_instance->_inputs)
    {
        std::string exts;
        for (const std::string &ext : input->getInputExtensions())
        {
            if (!exts.empty())
                exts += ";";
            exts += "*." + ext;
        }
        if (!allExts.empty())
            allExts += ";";
        allExts += exts;
        typeFilters += "|" + input->getInputDescription() + " (" + exts + ")|" + exts;
    }

    return "All supported soundfonts (" + allExts + ")|" + allExts + typeFilters;
}
