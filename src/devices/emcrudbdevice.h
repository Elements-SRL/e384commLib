#ifndef EMCRUDBDEVICE_H
#define EMCRUDBDEVICE_H

#include "udbutils.h"
#include "udbprogrammer.h"
#include "commandcoder.h"
#include "framemanager.h"

#define UDB_RX_BUFFER_SIZE 0x1000000 /*!< Number of bytes. Always use a power of 2 for efficient circular buffer management through index masking */
#define UDB_RX_BUFFER_MASK (UDB_RX_BUFFER_SIZE-1)
#define UDB_RX_TRANSFER_SIZE 0x100000  /*! 1MB, must be lower than 4MB */
#define UDB_RX_EXTENDED_BUFFER_SIZE (UDB_RX_BUFFER_SIZE+UDB_RX_TRANSFER_SIZE) /*!< Add space to be able to always store data from the XferData */
#define UDB_TX_TRIGGER_BUFFER_SIZE 5 // header, type, length = 1, payload[2]
#define UDB_PACKETS_PER_TRANSFER ((int)64)
#define UDB_START_PROTOCOL_TRIGGER_IN_ADDR 0x40
#define UDB_START_PROTOCOL_TRIGGER_IN_BIT 0
#define UDB_CYUSB_LIB_TEST_FAKE_ID "DEMO_CYUSB_LibLoadTest" /*!< Fake device listed with e384_DEMO.pls, tests only the loading of e384_cyusb.dll */

#include "messagedispatcher.h"
#include "utils.h"

class EmcrUdbDevice : public MessageDispatcher {
public:
    EmcrUdbDevice(std::string deviceId);
    virtual ~EmcrUdbDevice();

    typedef enum {
        DeviceVersion10MHz = 0x0B,
        DeviceVersionDemo = 0xFD,
        DeviceVersionUndefined = 0xFF
    } DeviceVersion_t;

    typedef enum {
        /*! Subversions used for version = 0x0B */
        DeviceSubversionUDB_PCBV02 = 0x01,
        DeviceSubversionUDB_PCBV03 = 0x02,

        /*! Subversions used for version = 0xFD */
        DeviceSubversionCyUsbFake = 0x01,
        DeviceSubversionUDB_FAKE = 0x02,

        /*! Subversions used for Version = 0xFF */
        DeviceSubversionUndefined = 0xFF
    } DeviceSubversion_t ;

    typedef struct DeviceTuple {
        DeviceVersion_t version = DeviceVersionUndefined;
        DeviceSubversion_t subversion = DeviceSubversionUndefined;
        uint32_t fwVersion = 0;
    } DeviceTuple_t;

    static ErrorCodes_t detectDevices(std::vector <std::string> &deviceIds);
    static ErrorCodes_t getDeviceInfo(std::string deviceId, unsigned int &deviceVersion, unsigned int &deviceSubVersion, unsigned int &fwMajor, unsigned int &fwMinor, unsigned int &fwPatch);
    static ErrorCodes_t getDeviceType(std::string deviceId, DeviceTypes_t &type);
    static ErrorCodes_t getUpgradeInfo(DeviceTypes_t type, FwUpgradeInfo_t &info);
    static ErrorCodes_t isDeviceSerialDetected(std::string deviceId);
    static ErrorCodes_t isDeviceRecognized(std::string deviceId);
    static ErrorCodes_t connectDevice(std::string deviceId, MessageDispatcher * &messageDispatcher, std::string fwPath = UTL_DEFAULT_FW_PATH);
    static ErrorCodes_t isDeviceUpgradable(std::string deviceId);
    static ErrorCodes_t upgradeDevice(std::string deviceId);
    static ErrorCodes_t getUpgradeProgress(int32_t &progress);
    static ErrorCodes_t getDriverStatus(std::string &details);

    virtual ErrorCodes_t getDeviceInfo(unsigned int &deviceVersion, unsigned int &deviceSubVersion, unsigned int &fwMajor, unsigned int &fwMinor, unsigned int &fwPatch) override;

protected:
    typedef enum {
        RxParseLookForHeader,
        RxParseLookForLength,
        RxParseCheckNextHeader
    } RxParsePhase_t;

    /*************\
     *  Methods  *
    \*************/

    virtual ErrorCodes_t startCommunication(std::string fwPath) override;
    virtual ErrorCodes_t initializeHW() override;
    virtual ErrorCodes_t stopCommunication() override;

    virtual void handleCommunicationWithDevice() override;
    void sendCommandsToDevice();
    virtual bool writeRegistersAndActivateTriggers(TxTriggerType_t type);
    virtual uint32_t readDataFromDevice() override;
    virtual void parseDataFromDevice() override;

    virtual ErrorCodes_t initializeMemory() override;
    virtual void deinitializeMemory() override;

    /****************\
     *  Parameters  *
    \****************/

    /*! Device opened through e384_cyusb.dll.
    Bbulk endpoints are managed inside the DLL */
    cyw_device * dev = nullptr;

    /*! Rx consts */
    uint32_t readDataTransferSize = UDB_RX_TRANSFER_SIZE;

    /***************\
     *  Variables  *
    \***************/

    bool fwLoadedFlag = false;

    /*! Variables used to access the tx msg buffer */
    uint32_t txMsgBufferReadOffset = 0; /*!< Offset of the part of buffer to be processed */

private:
    typedef struct OutputPacket {
        uint32_t header = 0x5aa55aa5;
        uint32_t type = 0;
        uint32_t valuesNum = 0;
        std::vector <uint32_t> addresses;
        std::vector <uint32_t> values;
    } OutputPacket_t;

    /*************\
     *  Methods  *
    \*************/

    static DeviceTuple_t getDeviceTuple(std::string deviceId);
    bool writeRegisters();
    bool activateTriggerIn(int address, int bit);
    bool writeToBulkOut(uint32_t * buffer);

    /***************\
     *  Variables  *
    \***************/

    uint32_t * txRawBulkBuffer = nullptr;
    uint32_t * txRawTriggerBuffer = nullptr;

    DeviceTuple_t deviceTuple;
};

#endif // EMCRUDBDEVICE_H
