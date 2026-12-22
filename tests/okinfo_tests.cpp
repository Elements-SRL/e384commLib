/*! \file okinfo_tests.cpp
 *  \brief Interpretation of the Opal Kelly info sector (OkInfo::parseInfoSector): ELNF block first,
 *  legacy six u16 when there is no magic, undefined when the magic is there but the block is not
 *  valid. No device and no FrontPanel needed.
 */

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "okinfo.h"
#include "test_common.h"

using e384test::check;
using Bytes = std::vector <uint8_t>;

namespace {

constexpr size_t UserInfoOffset = OK_USER_INFO_ADDRESS - OK_INFO_ADDRESS;

/*! Opal Kelly, 15/3, fw 7.1.2, protocol 2, serial "SN-0042" (42 bytes), CRC computed with zlib */
const Bytes OkVector = {
    0x45, 0x4C, 0x4E, 0x46, 0x01, 0x00, 0x1C, 0x00, 0x02, 0x00, 0x0F, 0x00, 0x03, 0x00, 0x07, 0x00,
    0x01, 0x00, 0x02, 0x00, 0x02, 0x00,
    0x53, 0x4E, 0x2D, 0x30, 0x30, 0x34, 0x32, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xC0, 0xB4, 0x19, 0x2C
};

/*! FTDI, 10/24, fw 1.2.3, protocol 5, hw 1/4/2/1 (30 bytes) */
const Bytes FtdiVector = {
    0x45, 0x4C, 0x4E, 0x46, 0x01, 0x00, 0x10, 0x00, 0x01, 0x00, 0x0A, 0x00, 0x18, 0x00, 0x01, 0x00,
    0x02, 0x00, 0x03, 0x00, 0x05, 0x00, 0x01, 0x04, 0x02, 0x01, 0x21, 0x22, 0xBA, 0x64
};

Bytes erasedSector() {
    return Bytes(OK_INFO_SIZE, 0xFF);
}

void putWords(Bytes &sector, const std::vector <uint16_t> &words) {
    for (size_t i = 0; i < words.size(); i++) {
        sector[2 * i] = (uint8_t)(words[i] & 0xFF);
        sector[2 * i + 1] = (uint8_t)(words[i] >> 8);
    }
}

void putUserInfo(Bytes &sector) {
    for (size_t i = 0; i < OK_USER_INFO_SIZE; i++) {
        sector[UserInfoOffset + i] = (uint8_t)(i * 7 + 3);
    }
}

/*! The interpretation of OkProgrammer::getDeviceInfo before the ELNF block (e384commLib 0.51.0) */
OkInfo::InfoStruct_t oldInterpretation(const Bytes &sector) {
    OkInfo::InfoStruct_t info;
    uint16_t buffer16[5];
    std::memcpy(buffer16, sector.data(), sizeof(buffer16));
    info.deviceVersion = buffer16[0];
    info.deviceSubVersion = buffer16[1];
    info.fpgaFwVersion.major = buffer16[2];
    info.fpgaFwVersion.minor = buffer16[3];
    info.fpgaFwVersion.patch = buffer16[4];
    info.userInfo.assign(sector.begin() + UserInfoOffset, sector.begin() + UserInfoOffset + OK_USER_INFO_SIZE);
    return info;
}

bool sameTuple(const OkInfo::InfoStruct_t &a, const OkInfo::InfoStruct_t &b) {
    return a.deviceVersion == b.deviceVersion && a.deviceSubVersion == b.deviceSubVersion &&
            a.fpgaFwVersion.major == b.fpgaFwVersion.major && a.fpgaFwVersion.minor == b.fpgaFwVersion.minor &&
            a.fpgaFwVersion.patch == b.fpgaFwVersion.patch && a.userInfo == b.userInfo;
}

bool isUndefined(const OkInfo::InfoStruct_t &info) {
    return info.deviceVersion == 0xFF && info.deviceSubVersion == 0xFF && info.fpgaFwVersion.major == 0 &&
            info.fpgaFwVersion.minor == 0 && info.fpgaFwVersion.patch == 0 && info.source == OkInfo::Source::None;
}

OkInfo::InfoStruct_t parse(const Bytes &sector) {
    OkInfo::InfoStruct_t info;
    /*! Stale values, to check that the parser overwrites everything */
    info.deviceVersion = 1;
    info.deviceSubVersion = 2;
    info.fpgaFwVersion.major = 3;
    info.userInfo = {9, 9, 9};
    info.infoProblem = "stale";
    OkInfo::parseInfoSector(sector, info);
    return info;
}

void testLegacy() {
    /*! Legacy info without userInfo: same tuple as before */
    Bytes sector = erasedSector();
    putWords(sector, {13, 2, 9, 1, 0, 1});
    OkInfo::InfoStruct_t info = parse(sector);
    check(info.source == OkInfo::Source::Legacy, "legacy: source Legacy");
    check(sameTuple(info, oldInterpretation(sector)), "legacy without userInfo: same as 0.51.0");
    check(info.deviceVersion == 13 && info.deviceSubVersion == 2 && info.fpgaFwVersion.major == 9 &&
          info.fpgaFwVersion.minor == 1 && info.fpgaFwVersion.patch == 0 && info.protocol == 1, "legacy: 13/2/9.1.0, protocol 1");
    check(info.userInfo.size() == OK_USER_INFO_SIZE, "legacy: userInfo of 32 KiB");
    check(info.infoProblem.empty(), "legacy: no problem");

    /*! Legacy info with userInfo: same tuple and same userInfo as before (the rest of the sector is not
     *  required to be erased) */
    putUserInfo(sector);
    info = parse(sector);
    check(info.source == OkInfo::Source::Legacy, "legacy + userInfo: source Legacy");
    check(sameTuple(info, oldInterpretation(sector)), "legacy with userInfo: same as 0.51.0");

    /*! Garbage between the legacy words and the userInfo: still the legacy tuple, as before */
    sector[100] = 0x00;
    info = parse(sector);
    check(info.source == OkInfo::Source::Legacy && sameTuple(info, oldInterpretation(sector)), "legacy + other data: same as 0.51.0");

    /*! Erased sector: the legacy interpretation gives 0xFFFF, as before */
    Bytes erased = erasedSector();
    info = parse(erased);
    check(info.source == OkInfo::Source::Legacy && sameTuple(info, oldInterpretation(erased)), "erased sector: same as 0.51.0");
    check(info.deviceVersion == 0xFFFF && info.deviceSubVersion == 0xFFFF, "erased sector: 0xFFFF / 0xFFFF");

    /*! All 0x00 */
    Bytes zero(OK_INFO_SIZE, 0x00);
    info = parse(zero);
    check(info.source == OkInfo::Source::Legacy && sameTuple(info, oldInterpretation(zero)), "all zero sector: same as 0.51.0");
}

void testInfoLayout() {
    Bytes sector = erasedSector();
    std::copy(OkVector.begin(), OkVector.end(), sector.begin());
    putUserInfo(sector);
    OkInfo::InfoStruct_t info = parse(sector);
    check(info.source == OkInfo::Source::InfoLayout, "block: source InfoLayout");
    check(info.deviceVersion == 15 && info.deviceSubVersion == 3, "block: 15/3");
    check(info.fpgaFwVersion.major == 7 && info.fpgaFwVersion.minor == 1 && info.fpgaFwVersion.patch == 2, "block: fw 7.1.2");
    check(info.protocol == 2, "block: protocol 2");
    check(info.infoProblem.empty(), "block: no problem");
    check(info.userInfo == Bytes(sector.begin() + UserInfoOffset, sector.end()), "block: userInfo read as before");

    /*! Without userInfo (second half erased) */
    Bytes noUser = erasedSector();
    std::copy(OkVector.begin(), OkVector.end(), noUser.begin());
    info = parse(noUser);
    check(info.source == OkInfo::Source::InfoLayout && info.userInfo == Bytes(OK_USER_INFO_SIZE, 0xFF), "block without userInfo");
}

void testInvalidBlock() {
    /*! Magic and wrong CRC: undefined, never the legacy words (they would be 0x4C45, 0x464E, ...) */
    Bytes sector = erasedSector();
    std::copy(OkVector.begin(), OkVector.end(), sector.begin());
    sector[40] ^= 0x01;
    putUserInfo(sector);
    OkInfo::InfoStruct_t info = parse(sector);
    check(isUndefined(info), "magic + wrong CRC: undefined");
    check(info.infoProblem.find("CRC") != std::string::npos, "magic + wrong CRC: problem mentions the CRC (" + info.infoProblem + ")");
    check(info.userInfo == Bytes(sector.begin() + UserInfoOffset, sector.end()), "magic + wrong CRC: userInfo still read");
    check(info.deviceVersion != 0x4C45, "magic + wrong CRC: magic not read as a version");

    /*! FTDI block in an Opal Kelly sector */
    Bytes ftdi = erasedSector();
    std::copy(FtdiVector.begin(), FtdiVector.end(), ftdi.begin());
    info = parse(ftdi);
    check(isUndefined(info) && info.infoProblem.find("payload kind") != std::string::npos, "FTDI block in an OK sector: undefined");

    /*! Unknown layout version */
    Bytes layout2 = erasedSector();
    std::copy(OkVector.begin(), OkVector.end(), layout2.begin());
    layout2[4] = 2;
    info = parse(layout2);
    check(isUndefined(info) && info.infoProblem.find("layout version 2") != std::string::npos, "layout 2: undefined");
}

void testShortSectors() {
    /*! Shorter buffers never cause reads out of bounds; the userInfo is left empty */
    OkInfo::InfoStruct_t info = parse(Bytes());
    check(isUndefined(info) && info.userInfo.empty(), "empty sector: undefined");
    info = parse(Bytes(11, 0x00));
    check(isUndefined(info) && info.userInfo.empty(), "11 bytes without magic: undefined");
    Bytes twelve(12, 0x00);
    putWords(twelve, {15, 3, 4, 0, 0, 1});
    info = parse(twelve);
    check(info.source == OkInfo::Source::Legacy && info.deviceVersion == 15 && info.userInfo.empty(), "12 bytes: legacy, no userInfo");
    info = parse(Bytes(OkVector.begin(), OkVector.begin() + 41));
    check(isUndefined(info) && !info.infoProblem.empty(), "41 bytes of block: undefined");
    info = parse(OkVector);
    check(info.source == OkInfo::Source::InfoLayout && info.userInfo.empty(), "block only: valid, no userInfo");

    OkInfo::InfoStruct_t stale = parse(OkVector);
    OkInfo::setUndefined(stale);
    check(isUndefined(stale) && stale.userInfo.empty() && stale.infoProblem.empty(), "setUndefined");
}

} // namespace

int main() {
    testLegacy();
    testInfoLayout();
    testInvalidBlock();
    testShortSectors();
    return e384test::summary("okinfo_tests");
}
