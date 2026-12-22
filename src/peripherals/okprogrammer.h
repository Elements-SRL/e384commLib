#ifndef OKPROGRAMMER_H
#define OKPROGRAMMER_H

#define OK_FPGA_ADDRESS 0x110000
#define OK_FPGA_SIZE    0xEF0000

#include "utils.h"
#include "okFrontPanelDLL.h"
#include "okinfo.h" /*!< OK_INFO_ADDRESS, OK_INFO_SIZE, OK_USER_INFO_ADDRESS, OK_USER_INFO_SIZE, InfoStruct_t */

#include <string>

class OkProgrammer {
public:    
    typedef enum FlashBlock {
        BlockInfo,
        BlockFPGA
    } FlashBlock_t;

    /*! Defined in okinfo.h, where they can be used without FrontPanel */
    typedef OkInfo::FwVersion_t FwVersion_t;
    typedef OkInfo::InfoStruct_t InfoStruct_t;

    OkProgrammer();

    /*! \brief Opens (flag true) or closes (flag false) the device.
     *  \return true if the device was opened (flag true) or closed (flag false). */
    bool connect(std::string serial, bool flag);
    /*! \brief Reads the info sector and interprets it with OkInfo::parseInfoSector() (ELNF block first,
     *  then the legacy six u16).
     *  \return false if the device is not open or the flash cannot be read: info is then undefined. */
    bool getDeviceInfo(InfoStruct_t &info);

    static uint32_t getRequiredLength(FlashBlock_t block);
    static uint32_t getStartAddress(FlashBlock_t block);
    // void programFlashBlock(FlashBlock_t block, char * buffer, unsigned int length);
    // bool verifyFlashBlock(FlashBlock_t block, char * buffer, unsigned int length);
    // int32_t getProgress();

private:
    // long writeData(unsigned char * buffer, unsigned long length);
    // long readData(unsigned char * buffer, unsigned long length);

    bool readFlashBlock(FlashBlock_t block, unsigned char * buffer);
    // void eraseFlashBlock(FlashBlock_t block);
    // void writeFlashBlock(FlashBlock_t block, char * buffer, unsigned int length);

    okCFrontPanel dev;
};

#endif // OKPROGRAMMER_H
