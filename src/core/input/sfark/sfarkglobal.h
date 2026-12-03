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

#ifndef SFARKGLOBAL_H
#define SFARKGLOBAL_H

#include <cstdint>
#include "zlib.h"

class SfArkInfo_LPC
{
public:
    SfArkInfo_LPC();

    float   AcHist[129*4];
    int16_t  History[256];
    int16_t  DecodeHist[128];
};

class SfArkInfo_v2
{
public:
    SfArkInfo_v2();

    short           BitFramePackMethod;
    z_stream        Zip;
    SfArkInfo_LPC   Lpc;
    int16_t          PrevDataShiftVal[20];
    uint16_t         PrevUnpack2EncodeCnt;
    uint16_t         PrevUnpack3EncodeCnt;
    uint16_t         CalcShiftEncodeCnt;
    uint16_t         ShiftEncodeCnt;
    uint16_t         NumShortsInLpcBlock;	// 4096 or 1024
    uint16_t         NumShortsInLpcFrame;	// 128 or 8
    uint8_t          Unpack2EncodeLimit;
    uint8_t          Unpack3EncodeLimit;
    unsigned char   LpcCurrHistNum;
};

class PackItem
{
public:
    PackItem();

    unsigned char           EncodeCnt;
    unsigned char           BitShiftAmt;
    union
    {
        unsigned short      Data1;
        PackItem *          NextItemArray;
    } u;
};

class SfArkInfo_v1
{
public:
    SfArkInfo_v1();

    int                 PartFileHandle;
    unsigned char *     OutbufPtr;
    unsigned char *     DecompBuf;
    const char *        AppFontName;
    PackItem *          PackItemArray;
    PackItem *          CurPackItemArray;
    unsigned int        VarDecodeDWord;
    unsigned int        VarDecodeByteCnt;
    unsigned int        EncodeCnt;
    unsigned short      PrevBytesInDecompBuf;
    unsigned short      BytesInDecompBuf;
    unsigned int        FirstEncodeCnt;
    unsigned int        SecondEncodeCnt;
    unsigned char       PartNum;
    unsigned char       BlockFlags;
};


class SfArkInfo
{
public:
    SfArkInfo();
    ~SfArkInfo();

    unsigned char * WorkBuffer1;
    unsigned char * WorkBuffer2;
    int             InputFileHandle;
    int             OutputFileHandle;

    // ==========================
    uint32_t         FileUncompSize;			// Read from sfArk file header
    int32_t          FileChksum;				// Read from sfArk file header
    uint32_t         LeadingPadUncompSize;	// Read from sfArk file header
    uint32_t         BitPackEndOffset;		// Read from sfArk file header
    // ==========================

    uint32_t         RunningUncompSize;
    int32_t          RunningChksum;
    uint32_t         NumBitsInRegister;
    uint32_t         BitRegister;
    unsigned short  InputBufIndex;
    unsigned short  InputBuf[2048];
    unsigned char   CompressType;			// Read from sfArk file header
    unsigned char   RunState;
    unsigned char   Percent;
    unsigned char   Flags;
    SfArkInfo_v2    v2;
    SfArkInfo_v1    v1;
};

#endif // SFARKGLOBAL_H
