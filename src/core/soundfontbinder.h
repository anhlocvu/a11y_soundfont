/***************************************************************************
**  a11y_soundfont - Pure C++17 Batch Binding & Delete Helpers            **
**  Copyright (C) 2026 a11y soundfont contributors (GPL-3.0)              **
***************************************************************************/

#ifndef SOUNDFONTBINDER_H
#define SOUNDFONTBINDER_H

#include "basetypes.h"
#include "idlist.h"
#include <string>
#include <vector>

class Soundfont;
class SoundfontManager;

struct StereoZoneEntry
{
    bool isStereoPair = false;
    EltID primaryZoneId{elementUnknown};
    EltID partnerZoneId{elementUnknown};
    EltID leftSampleId{elementUnknown};
    EltID rightSampleId{elementUnknown};
    std::string baseName;
};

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

bool resolveMutualStereoSamplePair(Soundfont * sf,
                                   int sampleIdx,
                                   int &outLeftIdx,
                                   int &outRightIdx);

std::vector<StereoZoneEntry> groupInstrumentZones(Soundfont * sf,
                                                  int sf2Index,
                                                  int instIndex);

std::vector<StereoZoneEntry> groupInstrumentZones(SoundfontManager * sm,
                                                  int sf2Index,
                                                  int instIndex);

bool findStereoPartnerZone(SoundfontManager * sm,
                           const EltID &zoneId,
                           EltID * outPrimaryId = nullptr,
                           EltID * outPartnerId = nullptr);

bool setZonePairGenerator(SoundfontManager * sm,
                          const EltID &zoneId,
                          const EltID &partnerZoneId,
                          AttributeType champ,
                          AttributeValue val,
                          bool commitUndo = true,
                          const std::string &editingSource = "generator_table:edit");

bool resetZonePairGenerator(SoundfontManager * sm,
                            const EltID &zoneId,
                            const EltID &partnerZoneId,
                            AttributeType champ,
                            bool commitUndo = true,
                            const std::string &editingSource = "generator_table:reset");

} // namespace SoundfontBinder

#endif // SOUNDFONTBINDER_H
