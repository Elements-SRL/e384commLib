#include "okinfo.h"

#include "infolayout.h"

namespace OkInfo {

namespace {

constexpr size_t LegacyInfoSize = 12;   /*!< Six u16 */
constexpr size_t UserInfoOffset = OK_USER_INFO_ADDRESS - OK_INFO_ADDRESS;

uint16_t get16(std::span <const uint8_t> in, size_t offset) {
    return (uint16_t)(in[offset] | (in[offset + 1] << 8));
}

void setUndefinedTuple(InfoStruct_t &info) {
    info.deviceVersion = UndefinedVersion;
    info.deviceSubVersion = UndefinedSubversion;
    info.fpgaFwVersion = FwVersion_t();
    info.protocol = 0;
}

} // namespace

void setUndefined(InfoStruct_t &info) {
    setUndefinedTuple(info);
    info.userInfo.clear();
    info.source = Source::None;
    info.infoProblem.clear();
}

void parseInfoSector(std::span <const uint8_t> sector, InfoStruct_t &info) {
    setUndefined(info);

    const InfoLayout::Result block = InfoLayout::decode(sector, InfoLayout::PayloadKind::OpalKelly);
    switch (block.status) {
    case InfoLayout::Status::Valid:
        info.deviceVersion = block.fields.productVersion;
        info.deviceSubVersion = block.fields.productSubversion;
        info.fpgaFwVersion.major = block.fields.fwMajor;
        info.fpgaFwVersion.minor = block.fields.fwMinor;
        info.fpgaFwVersion.patch = block.fields.fwPatch;
        info.protocol = block.fields.protocol;
        info.source = Source::InfoLayout;
        break;

    case InfoLayout::Status::NotPresent:
        if (sector.size() >= LegacyInfoSize) {
            info.deviceVersion = get16(sector, 0);
            info.deviceSubVersion = get16(sector, 2);
            info.fpgaFwVersion.major = get16(sector, 4);
            info.fpgaFwVersion.minor = get16(sector, 6);
            info.fpgaFwVersion.patch = get16(sector, 8);
            info.protocol = get16(sector, 10);
            info.source = Source::Legacy;
        }
        break;

    case InfoLayout::Status::Invalid:
        /*! The legacy info no longer exists: its bytes hold the (corrupted) block */
        info.infoProblem = block.problem;
        break;
    }

    if (sector.size() >= UserInfoOffset + OK_USER_INFO_SIZE) {
        const auto userInfo = sector.subspan(UserInfoOffset, OK_USER_INFO_SIZE);
        info.userInfo.assign(userInfo.begin(), userInfo.end());
    }
}

} // namespace OkInfo
