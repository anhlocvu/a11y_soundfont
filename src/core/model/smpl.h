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

#ifndef SMPL_H
#define SMPL_H

#include "basetypes.h"
#include "sound.h"
#include "treeitem.h"
#include "isynthsoundfont.h"
class Soundfont;

class Smpl: public TreeItem, public ISynthSample
{
public:
    Smpl(int row, TreeItem * parent, EltID id);
    virtual ~Smpl() override {}
    void decrementRow() { _row--; }

    void setName(std::string name);
    std::string getName() { return _name; }

    Sound _sound;
    uint16_t _wSampleLink;
    SFSampleLink _sfSampleType;

    // TreeItem implementation
    int childCount() const override;
    TreeItem * child(int row) override;
    std::string display() override;
    std::string sortText() override;
    int row() override { return _row; }
    int indexOfId(int id) override;

    // ISynthSample implementation
    bool loadData() override { _sound.loadSample(); return true; }
    void getData(uint32_t &length, int16_t * &data16, uint8_t * &data24, bool getCopy) override {
        _sound.getData(length, data16, data24, false, getCopy);
    }
    float getPeak() override { return _sound.getPeak(); }
    uint32_t getSampleRate() override { return _sound.getUInt32(champ_dwSampleRate); }
    uint32_t getLength() override { return _sound.getUInt32(champ_dwLength); }
    uint32_t getLoopStart() override { return _sound.getUInt32(champ_dwStartLoop); }
    uint32_t getLoopEnd() override { return _sound.getUInt32(champ_dwEndLoop); }
    uint32_t getRootKey() override { return _sound.getUInt32(champ_byOriginalPitch); }
    int32_t getPitchCorrection() override { return _sound.getInt32(champ_chPitchCorrection); }
    SFSampleLink getSampleType() override { return _sfSampleType; }
    int getLinkedSampleIndex() override { return _wSampleLink; }

private:
    int _row;
    std::string _name;
    std::string _nameSort;
};

#endif // SMPL_H
