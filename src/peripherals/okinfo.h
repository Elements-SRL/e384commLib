#ifndef OKINFO_H
#define OKINFO_H

/*! \file okinfo.h
 *  \brief Interpretation of the info sector of the Opal Kelly devices (sector 16 of the system
 *  flash, OK_INFO_ADDRESS), separated from the flash read so that it can be tested without a device.
 *
 *  The sector holds, at offset 0, either:
 *  - the "ELNF" info block, layout 1, payloadKind 2 (42 bytes), written by nvmtool. It is decoded by
 *    InfoLayout::decode() of ftdi_utils (infolayout.h), the same decoder used for the FTDI devices;
 *  - or the legacy info: six u16 little endian, version, subversion, fw major, minor, patch, protocol.
 *  The second half of the sector (OK_USER_INFO_ADDRESS) contains the userInfo, read in both cases.
 */

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#define OK_INFO_ADDRESS 0x100000
#define OK_INFO_SIZE    0x10000
#define OK_USER_INFO_ADDRESS 0x108000
#define OK_USER_INFO_SIZE    0x8000

namespace OkInfo {

inline constexpr uint16_t UndefinedVersion = 0xFF;      /*!< EmcrOpalKellyDevice::DeviceVersionUndefined */
inline constexpr uint16_t UndefinedSubversion = 0xFF;   /*!< EmcrOpalKellyDevice::DeviceSubversionUndefined */

/*! \brief Where the values of an InfoStruct come from. */
enum class Source {
    None,       /*!< Not read, or a block with the magic that is not valid (the tuple is undefined) */
    InfoLayout, /*!< "ELNF" block, layout 1 */
    Legacy      /*!< Six u16 at offset 0 */
};

typedef struct FwVersion {
    uint16_t major = 0;
    uint16_t minor = 0;
    uint16_t patch = 0;
} FwVersion_t;

typedef struct InfoStruct {
    uint16_t deviceVersion = UndefinedVersion;
    uint16_t deviceSubVersion = UndefinedSubversion;
    FwVersion_t fpgaFwVersion;
    std::vector <uint8_t> userInfo;
    /*! Added with the support of the ELNF block */
    uint16_t protocol = 0;
    Source source = Source::None;
    std::string infoProblem;    /*!< Why a block with the magic was rejected (empty otherwise) */
} InfoStruct_t;

/*! \brief Fills info from the content of the info sector.
 *  1. valid ELNF block -> tuple of the block;
 *  2. no magic -> six legacy u16, exactly as before (no check on the rest of the sector, because its
 *     second half holds the userInfo);
 *  3. magic present but block not valid -> undefined tuple (version and subversion 0xFF, fw 0.0.0)
 *     and infoProblem: the block occupies the bytes of the legacy info, which no longer exists, and
 *     the six u16 would be 0x4C45, 0x464E, ...
 *  userInfo is copied from offset OK_USER_INFO_ADDRESS - OK_INFO_ADDRESS in all cases (left empty if
 *  the sector is too short to contain it). A sector shorter than 12 bytes without magic gives an
 *  undefined tuple. */
void parseInfoSector(std::span <const uint8_t> sector, InfoStruct_t &info);

/*! \brief Undefined tuple, empty userInfo. */
void setUndefined(InfoStruct_t &info);

} // namespace OkInfo

#endif // OKINFO_H
