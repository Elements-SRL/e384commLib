#include "emcr192blm_el03c_mb03_mez06_fw_v10.h"

Emcr192Blm_EL03c_Mb03_Mez06_fw_v10::Emcr192Blm_EL03c_Mb03_Mez06_fw_v10(std::string di) :
    Emcr192Blm_EL03c_Mb03_Mez06_fw_v09(di) {

    rxWordOffsets[RxMessageCalEeepromDataLoad] = rxWordOffsets[RxMessageDoubleSyncStatus] + rxWordLengths[RxMessageDoubleSyncStatus];
    rxWordLengths[RxMessageCalEeepromDataLoad] = 1024;

    txDataWords = 3024;
    txDataWords = ((txDataWords+1)/2)*2; /*! Since registers are written in blocks of 2 16 bits words, create an even number */
    txMaxWords = txDataWords;
    txMaxRegs = (txMaxWords+1)/2; /*! Ceil of the division by 2 (each register is a 32 bits word) */

    /**********\
     * Coders *
    \**********/

    /*! Input controls */
    BoolCoder::CoderConfig_t boolConfig;
    DoubleCoder::CoderConfig_t doubleConfig;

    boolConfig.initialWord = 3020;
    boolConfig.initialBit = 0;
    boolConfig.bitsNum = 16;
    calibrationRamAddressCoder = new BoolArrayCoder(boolConfig);

    boolConfig.initialWord = 3021;
    boolConfig.initialBit = 0;
    boolConfig.bitsNum = 8;
    calibrationRamValueCoder = new BoolArrayCoder(boolConfig);

    boolConfig.initialWord = 3022;
    boolConfig.initialBit = 0;
    boolConfig.bitsNum = 24;
    calibrationRamSelectorCoder = new BoolOneHotCoder(boolConfig);

    txStatus->resize(txMaxWords);
}

ErrorCodes_t Emcr192Blm_EL03c_Mb03_Mez06_fw_v10::initializeHW() {
    Emcr192Blm_EL03c_Mb03_Mez06_fw_v09::initializeHW();
    this->forceOutMessage();
    this->stackOutgoingMessage(txStatus, {TxTriggerReadCalEeprom, ResetIndifferent});
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    this->setDebugBit(2, 15, true, true);
    return Success;
}
