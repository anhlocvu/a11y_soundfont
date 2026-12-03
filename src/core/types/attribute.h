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

#ifndef ATTRIBUTE_H
#define ATTRIBUTE_H

#include <string>
#include <vector>
#include "attributetypes.h"
#include "attributebase.h"

/// Attribute with English screen-reader-friendly descriptions and modulator target lists
class Attribute : public AttributeBase
{
public:
    Attribute() : AttributeBase() {}
    Attribute(AttributeType champ, bool isPrst) : AttributeBase(champ, isPrst) {}
    Attribute(AttributeType champ, bool isPrst, double value) : AttributeBase(champ, isPrst, value) {}
    Attribute(AttributeType champ, bool isPrst, AttributeValue storedValue) : AttributeBase(champ, isPrst, storedValue) {}

    /// Clear English description suitable for NVDA speech and labels
    static std::string getDescription(AttributeType champ, bool isPrst);

    /// Modulator target lists
    static const std::vector<AttributeType> &getAttributeListForMod(bool isPrst);
    static bool isValidAttributeForMod(AttributeType attribute, bool isPrst);

private:
    static const std::vector<AttributeType> s_attributesForPrstMod;
    static const std::vector<AttributeType> s_attributesForInstMod;
};

#endif // ATTRIBUTE_H
