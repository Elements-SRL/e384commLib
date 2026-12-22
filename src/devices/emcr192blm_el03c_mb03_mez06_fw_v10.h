#ifndef EMCR192BLM_EL_3C_MB_3_MEZ_6_FW_V1__H
#define EMCR192BLM_EL_3C_MB_3_MEZ_6_FW_V1__H

#include "emcr192blm_el03c_mb03_mez06_fw_v09.h"

class Emcr192Blm_EL03c_Mb03_Mez06_fw_v10 : public Emcr192Blm_EL03c_Mb03_Mez06_fw_v09 {
public:
    Emcr192Blm_EL03c_Mb03_Mez06_fw_v10(std::string di);

protected:
    ErrorCodes_t initializeHW();
};

#endif // EMCR192BLM_EL_3C_MB_3_MEZ_6_FW_V1__H
