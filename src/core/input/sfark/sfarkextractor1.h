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

/* Warning: this file has to be compiled with no SSE and no optimization ! */

#ifndef SFARKEXTRACTOR1_H
#define SFARKEXTRACTOR1_H

#include "abstractextractor.h"
#include <string>

class SfArkInfo;
class PackItem;

class SfArkExtractor1: public AbstractExtractor
{
public:
    SfArkExtractor1(const char * fileName);

    virtual ~SfArkExtractor1();
    bool extract(const char * outputFilePath) override;
    bool isVersion1();
    std::string getError() override
    {
        std::string error;
        switch (_error)
        {
        case SFARKERR_OK: error = "Success"; break;
        case SFARKERR_APP: error = "Program error"; break;
        case SFARKERR_MEM: error = "Need more RAM"; break;
        case SFARKERR_BADHDR: error = "Corrupt header"; break;
        case SFARKERR_NOID: error = "ID not found. File is corrupt or not a compressed soundfont."; break;
        case SFARKERR_BADHDRSUM: error = "Header checksum fails"; break;
        case SFARKERR_OLDVERS: error = "Encrypted file"; break;
        case SFARKERR_UNKCOMP: error = "Unknown compression"; break;
        case SFARKERR_BADCOMP: error = "Bad compressed data"; break;
        case SFARKERR_BADLEN: error = "Bad bit-packed block length"; break;
        case SFARKERR_BADUNPACK: error = "Bad bit unpacking"; break;
        case SFARKERR_BADCNT: error = "Bad encode count"; break;
        case SFARKERR_BADSHIFTCNT: error = "Bad shift position"; break;
        case SFARKERR_CHKSUM: error = "Data checksum isn't correct"; break;
        case SFARKERR_SAVE: error = "Can't save data to soundfont"; break;
        case SFARKERR_SFARKOPEN: error = "Can't open compressed file"; break;
        case SFARKERR_SFOPEN: error = "Can't create soundfont file"; break;
        case SFARKERR_POS: error = "Can't set file position"; break;
        case SFARKERR_SFARKREAD: error = "Can't read from compressed file"; break;
        default: error = "Unknown error (" + std::to_string(_error) + ")"; break;
        }
        return error;
    }

private:
    enum SfArkError
    {
        SFARKERR_OK             =  0,   // Success
        SFARKERR_APP            = -1,   // Program error
        SFARKERR_MEM            = -2,   // Need more RAM
        SFARKERR_BADHDR         = -3,   // Corrupt header
        SFARKERR_NOID           = -4,   // ID not found. File is corrupt or not a compressed soundfont
        SFARKERR_BADHDRSUM      = -5,   // Header checksum fail
        SFARKERR_OLDVERS        = -6,   // Encrypted file
        SFARKERR_UNKCOMP        = -7,   // Unknown compression
        SFARKERR_BADCOMP        = -8,   // Bad compressed data
        SFARKERR_BADLEN         = -9,   // Bad bit-packed block length
        SFARKERR_BADUNPACK      = -10,  // Bad bit unpacking
        SFARKERR_BADCNT         = -11,  // Bad encode count
        SFARKERR_BADSHIFTCNT    = -12,  // Bad shift position
        SFARKERR_CHKSUM         = -13,  // Data checksum isn't correct
        SFARKERR_SAVE           = -14,  // Can't save data to soundfont
        SFARKERR_SFARKOPEN      = -15,  // Can't open compressed file
        SFARKERR_SFOPEN         = -16,  // Can't create soundfont file
        SFARKERR_POS            = -17,  // Can't set file position
        SFARKERR_SFARKREAD      = -18   // Can't read from compressed file
    };

    enum RunState
    {
        SFARK_DONE      = 0,
        SFARK_BITPACK   = 2,
        SFARK_LZIP      = 3
    };

    enum Flags
    {
        SFARK_OUT_OPEN  = 1,
        SFARK_IN1_OPEN  = 2,
        SFARK_IN2_OPEN  = 4,
        SFARK_TEMP_MADE = 8
    };

    int32_t extractSfArk(const char *inputFile, const char *outputFile);
    int32_t openSfarkFile(const char *name);
    int32_t createSfFile(const void * name);
    int32_t setSfarkFilePos(long offset);
    int32_t readSfarkFile(void *ptr, uint32_t count);
    int32_t writeToFontFile(const void * ptr, uint32_t count);
    void schur(uint32_t dataSize, int32_t * dest);
    void lpcDecode(const int32_t * array, uint32_t frameSize, uint32_t numFrames, const int16_t * src, int16_t * dest);
    void lpcClear();
    void lpcUnpack(uint32_t dataSizeInWords, uint32_t maskVal);
    int32_t bitRegisterFill();
    int32_t bitRead(unsigned char bitsToRead);
    unsigned char bitReadFlag();
    int32_t bitReadBuf(unsigned char * bufptr, uint32_t bytesToRead);
    void addToChksum(uint32_t dataSizeInWords);
    int32_t uncompressTurbo(uint32_t dataSizeInWords);
    int32_t uncompressFast(uint32_t dataSizeInWords);
    int32_t readSfarkByte();
    uint32_t readSfarkBits(uint16_t numOfBits);
    void flushToOutBuf();
    unsigned char decodeData(uint32_t * dataRet, PackItem * arrayPtr, int32_t encodeCnt);
    uint32_t flushPackItemsToOutBuf(uint32_t len);
    uint32_t decompBlock3(uint32_t blockSize);
    uint32_t decompBlock2(uint32_t blockSize);
    uint32_t decompBlock1(uint32_t len);
    int32_t decompLspackBlock();
    int32_t assembleParts();
    void getTempPartName(char partNum);
    void initV1vars();
    int32_t seekNextLspackPart();
    void addToCrc32(uint32_t count);
    int32_t SfarkExtract();
    int16_t getBitPackCnt(int16_t prevVal);
    int32_t unpackBitData(uint32_t dataSizeInWords);
    int32_t SfarkBeginExtract(const void *sfontName);
    int32_t loadSfarkHeader();
    void cleanFiles();
    int32_t skipEmbeddedText();
    int32_t SfarkOpen(const char *sfarkName);
    void closeFile(int32_t fh);

    void lpcCorrelation(uint32_t frameSize, const float * src, uint32_t totalFrames, float * dest);
    void lpcAddAcHist(const float * src, uint32_t frameSize, float * dest);
    void delta1(int16_t * destptr, int16_t * srcptr, uint32_t dataSizeInWords, int16_t * prevVal);
    void delta2(int16_t * dest, int16_t * src, uint32_t dataSizeInWords, int16_t * prevVal);
    void delta3(int16_t * dest, int16_t * src, uint32_t dataSizeInWords, int16_t * prevVal);
    uint32_t shiftBitsLookup(uint32_t val);
    void applyShift(int16_t * dataptr, uint32_t dataSizeInWords, uint16_t * srcptr);
    uint32_t get_ulong(unsigned char * ptr);
    uint16_t get_ushort(unsigned char * ptr);
    void freeMemList(PackItem **list);
    int32_t makePackItemList(uint32_t * dataArray, uint32_t dataArraySize, uint32_t lowLimit, const uint16_t * dataWordMap,
                            const unsigned char *encodeCntMap, PackItem ** packArrayList, uint32_t * encodeCntPtr);

    SfArkInfo * _sfArkInfo;
    SfArkFileManager _fileManager;
    SfArkError _error;
};

#endif // SFARKEXTRACTOR1_H
