/***************************************************************************
**  a11y_soundfont - Pure C++17 Batch Binding & Delete Helpers            **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef SOUNDFONTBINDER_H
#define SOUNDFONTBINDER_H

#include "idlist.h"
#include <string>

class SoundfontManager;

struct BatchBindResult
{
    bool success = false;
    int boundCount = 0;
    IdList createdZones;
    std::string message;
};

struct BatchDeleteResult
{
    int deletedCount = 0;
    int skippedReferencedCount = 0;
    std::string message;
};

namespace SoundfontBinder
{

BatchBindResult bindSamplesToInstrument(SoundfontManager * sm,
                                        int sf2Index,
                                        const IdList &sampleIds,
                                        int targetInstIndex,
                                        bool commitUndo = true);

BatchBindResult bindInstrumentsToPreset(SoundfontManager * sm,
                                        int sf2Index,
                                        const IdList &instIds,
                                        int targetPrstIndex,
                                        bool commitUndo = true);

BatchDeleteResult deleteElements(SoundfontManager * sm,
                                 const IdList &ids,
                                 bool commitUndo = true);

} // namespace SoundfontBinder

#endif // SOUNDFONTBINDER_H
