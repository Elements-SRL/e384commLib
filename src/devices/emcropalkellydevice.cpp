#include "emcropalkellydevice.h"

#include "okfrontpanelwrapper.h"
#include "speed_test.h"

#include "emcr192blm_el03c_mb02_mez03_fw_v01.h"
#include "emcr192blm_el03c_mb02_mez03_fw_v02.h"
#include "emcr192blm_el03c_mb02_mez03_fw_v03.h"
#include "emcr192blm_el03c_mb02_mez03_fw_v04.h"
#include "emcr192blm_el03c_mb02_mez03_fw_v05.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v01.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v02.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v03.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v04.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v05.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v06.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v08.h"
#include "emcr192blm_el03c_mb03_mez04_fw_v09.h"
#include "emcr192blm_el03c_mb03_mez06_fw_v07.h"
#include "emcr192blm_el03c_mb03_mez06_fw_v09.h"
#include "emcr192blm_el08b_mb03_mez06_fw_v09.h"
#include "emcr192blm_el08b_mb02_mez03_fw_v09.h"
#include "emcr8blm_el03c_digbrd_fw_v01.h"
#include "emcr8blm_el08b_digbrd_fw_v01.h"
#include "emcr384nanopores.h"
#include "emcr384nanopores_sr7p5khz_v01.h"
#include "emcr384patchclamp_prot_v01_fw_v02.h"
#include "emcr384patchclamp_prot_v04_fw_v03.h"
#include "emcr384patchclamp_prot_v04_fw_v04.h"
#include "emcr384patchclamp_prot_v04_fw_v05.h"
#include "emcr384patchclamp_prot_v05_fw_v06.h"
#include "emcr384patchclamp_el07cd_prot_v06_fw_v02.h"
#include "emcr384patchclamp_el07c_prot_v07_fw_v03.h"
#include "emcr384patchclamp_el07c_prot_v08_fw_v04.h"
#include "emcr384patchclamp_el07e_fw_v04.h"
#include "emcr384patchclamp_el07e_fw_v05.h"
#include "emcr384patchclamp_el07e_fw_v06.h"
#include "emcr384patchclamp_el07e_fw_v07.h"
#include "emcr16patchclamp_el07e_digbrd_fw_v01.h"
#include "emcr384voltageclamp_prot_v04_fw_v03.h"
#include "emcrtestboardel07ab.h"
#include "emcrtestboardel07cd.h"
#include "emcrtestboardel05c5_v01.h"
#include "emcr4x10mhz.h"
#include "emcr2x10mhz.h"
#include "emcr2x10mhz_fet.h"
#include "emcr2x10mhz_sb_pcbv02_festim.h"
#include "emcr4x10mhz_sb_pcbv02_festim_ch12_v01.h"
#include "emcr10mhzsb.h"
#include "emcr24x10mhz_only8ch.h"
#include "emcr24x10mhz_el05c12_pcbv01.h"
#include "emcr24x10mhz_el05c34_pcbv01.h"
#include "emcr24x10mhz_el05c1_pcbv02.h"
#include "emcr24x10mhz_el05c2_pcbv02.h"
#include "emcr24x10mhz_el05c3_pcbv02.h"
#include "emcr24x10mhz_el05c4_pcbv02.h"
#include "emcr24x10mhz_el05c1_pcbv02_fwv05.h"
#include "emcr24x10mhz_el05c2_pcbv02_fwv05.h"
#include "emcr24x10mhz_el05c3_pcbv02_fwv05.h"
#include "emcr24x10mhz_el05c4_pcbv02_fwv05.h"
#include "emcr24x10mhz_only8ch.h"
#include "emcr32x10mhz_el05c2_pcbv01.h"
#include "emcrqc01atb_v01.h"
/*! Fake device that generates synthetic data */
#include "emcr384nanoporesfake.h"
#include "emcr384patchclampfake.h"
#include "emcrtestboardel07cdfake.h"
#include "emcr4x10mhzfake.h"
#include "emcr2x10mhzfake.h"
#include "emcroklibloadtestfake.h"

static const std::vector <std::vector <uint32_t> > deviceTupleMapping = {
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion10MHz_SB_EL05a, 1, Device10MHz_SB_V01},                                                  //   11,  3,  1 : 10MHz nanopore reader, single board with EL05a
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion10MHz_SB_EL05a_PCBV03, 1, Device10MHz_SB_V01},                                           //   11, 15,  1 : 10MHz nanopore reader, single board with EL05a
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion2x10MHz_PCBV02_EL05a, 6, Device2x10MHz_PCBV02_FWV06},                                    //   11,  4,  6 : 2 channels 10MHz nanopore reader, with EL05a
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion4x10MHz_SB_EL05a_PCBV01, 1, Device4x10MHz_SB_PCBV01_FWV01},                              //   11,  9,  1 : 4 channels 10MHz nanopore reader, single board with EL05a
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion4x10MHz_SB_EL05a_PCBV01, 2, Device4x10MHz_SB_PCBV01_FWV02},                              //   11,  9,  2 : 4 channels 10MHz nanopore reader, single board with EL05a with protocol reset
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion4x10MHz_SB_EL05a_PCBV02, 1, Device4x10MHz_SB_PCBV01_FWV02},                              //   11, 11,  1 : 4 channels 10MHz nanopore reader, single board with EL05a with protocol reset
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion2x10MHz_SB_EL05a_PCBV02_FEStim, 1, Device2x10MHz_SB_PCBV02_FWV01_FEStim},                //   11, 12,  1 : 2 channels 10MHz nanopore reader, single board with EL05a with protocol reset and stimulus from the front end
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c34, 1, Device24x10MHz_Only8Ch_PCBV01_EL05c4},                       //   11, 13,  1 : 24 channels 10MHz nanopore reader, but only 8 active, slot 1 EL05c4
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c34, 2, Device24x10MHz_Only8Ch_PCBV01_EL05c3},                       //   11, 13,  2 : 24 channels 10MHz nanopore reader, but only 8 active, slot 2 EL05c3
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c34, 3, Device24x10MHz_Only8Ch_PCBV01_EL05c4},                       //   11, 13,  3 : 24 channels 10MHz nanopore reader, but only 8 active, slot 3 EL05c4
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c34, 4, Device24x10MHz_PCBV01_EL05c34},                              //   11, 13,  4 : 24 channels 10MHz nanopore reader, slot 1 EL05c4, slot 2 EL05c3, slot 3 EL05c4
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c12, 1, Device24x10MHz_Only8Ch_PCBV01_EL05c1},                       //   11, 14,  1 : 24 channels 10MHz nanopore reader, but only 8 active, slot 1 EL05c1
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c12, 2, Device24x10MHz_Only8Ch_PCBV01_EL05c1},                       //   11, 14,  2 : 24 channels 10MHz nanopore reader, but only 8 active, slot 2 EL05c1P
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c12, 3, Device24x10MHz_Only8Ch_PCBV01_EL05c2},                       //   11, 14,  3 : 24 channels 10MHz nanopore reader, but only 8 active, slot 3 EL05c2
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_PCBV01_EL05c12, 4, Device24x10MHz_PCBV01_EL05c12},                              //   11, 14,  4 : 24 channels 10MHz nanopore reader, slot 1 EL05c1, slot 2 EL05c1P, slot 3 EL05c2
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion32x10MHz_EL05c2_PCBV01, 1, Device32x10MHz_PCBV01_EL05c2},                                //   11, 16,  1 : 32 channels 10MHz nanopore reader, EL05c2
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c1_PCBV02, 4, Device24x10MHz_PCBV02_EL05c1},                                //   11, 17,  4 : 24 channels 10MHz nanopore reader, EL05c1
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c2_PCBV02, 4, Device24x10MHz_PCBV02_EL05c2},                                //   11, 20,  4 : 24 channels 10MHz nanopore reader, EL05c2
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c3_PCBV02, 4, Device24x10MHz_PCBV02_EL05c3},                                //   11, 18,  4 : 24 channels 10MHz nanopore reader, EL05c3
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c4_PCBV02, 4, Device24x10MHz_PCBV02_EL05c4},                                //   11, 19,  4 : 24 channels 10MHz nanopore reader, EL05c4
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c1_PCBV02, 5, Device24x10MHz_PCBV02_EL05c1_FWV05},                          //   11, 17,  5 : 24 channels 10MHz nanopore reader, EL05c1
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c2_PCBV02, 5, Device24x10MHz_PCBV02_EL05c2_FWV05},                          //   11, 20,  5 : 24 channels 10MHz nanopore reader, EL05c2
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c3_PCBV02, 5, Device24x10MHz_PCBV02_EL05c3_FWV05},                          //   11, 18,  5 : 24 channels 10MHz nanopore reader, EL05c3
    {EmcrOpalKellyDevice::DeviceVersion10MHz, EmcrOpalKellyDevice::DeviceSubversion24x10MHz_EL05c4_PCBV02, 5, Device24x10MHz_PCBV02_EL05c4_FWV05},                          //   11, 19,  5 : 24 channels 10MHz nanopore reader, EL05c4
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB02Mez03, 1, Device192Blm_el03c_mb02_mez03_fw_v01},                       //   13,  1,  1 : 192-channel EL03c (Analog V03, Motherboard V02, Mezzanine V03)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB02Mez03, 2, Device192Blm_el03c_mb02_mez03_fw_v02},                       //   13,  1,  2 : 192-channel EL03c (Analog V03, Motherboard V02, Mezzanine V03)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB02Mez03, 3, Device192Blm_el03c_mb02_mez03_fw_v03},                       //   13,  1,  3 : 192-channel EL03c (Analog V03, Motherboard V02, Mezzanine V03)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB02Mez03, 4, Device192Blm_el03c_mb02_mez03_fw_v04},                       //   13,  1,  4 : 192-channel EL03c (Analog V03, Motherboard V02, Mezzanine V03)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB02Mez03, 5, Device192Blm_el03c_mb02_mez03_fw_v05},                       //   13,  1,  5 : 192-channel EL03c (Analog V03, Motherboard V02, Mezzanine V03)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 1, Device192Blm_el03c_mb03_mez04_fw_v01},                       //   13,  2,  1 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 2, Device192Blm_el03c_mb03_mez04_fw_v02},                       //   13,  2,  2 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 3, Device192Blm_el03c_mb03_mez04_fw_v03},                       //   13,  2,  3 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 4, Device192Blm_el03c_mb03_mez04_fw_v04},                       //   13,  2,  4 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 5, Device192Blm_el03c_mb03_mez04_fw_v05},                       //   13,  2,  5 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 6, Device192Blm_el03c_mb03_mez04_fw_v06},                       //   13,  2,  6 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 8, Device192Blm_el03c_mb03_mez04_fw_v08},                       //   13,  2,  8 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez04, 9, Device192Blm_el03c_mb03_mez04_fw_v09},                       //   13,  2,  9 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez06, 7, Device192Blm_el03c_mb03_mez06_fw_v07},                       //   13,  5,  7 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V06)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL03c_MB03Mez06, 9, Device192Blm_el03c_mb03_mez06_fw_v09},                       //   13,  5,  9 : 192-channel EL03c (Analog V03, Motherboard V03, Mezzanine V06)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL08b_MB03Mez06, 9, Device192Blm_el08b_mb03_mez06_fw_v09},                       //   13,  8,  9 : 192-channel EL08b (Analog V01, Motherboard V03, Mezzanine V06)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion192Blm_EL08b_MB02Mez03, 9, Device192Blm_el08b_mb02_mez03_fw_v09},                       //   13,  9,  9 : 192-channel EL08b (Analog V01, Motherboard V02, Mezzanine V03)
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion8Blm_EL03c_DigitalTester_PCBV01, 1, Device8Blm_el03c_digitalTester_fw_v01},             //   13,  3,  1 : 8-channels device consisting of a single 8-channels analog board
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion8Blm_EL03c_DigitalTester_PCBV01b, 1, Device8Blm_el03c_digitalTester_fw_v01},            //   13,  4,  1 : 8-channels device consisting of a single 8-channels analog board
    {EmcrOpalKellyDevice::DeviceVersion192Blm, EmcrOpalKellyDevice::DeviceSubversion8Blm_EL08b_DigitalTester, 1, Device8Blm_el08b_digitalTester_fw_v01},                    //   13,  7,  1 : 8-channels device consisting of a single 8-channels analog board
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07c_FirstProto, 2, Device384PatchClamp_prot_el07c_v06_fw_v02},             //   15,  1,  2 : 384-channel EL07c (Analog V03, Motherboard V02, Mezzanine V03)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07c_TemperatureControl, 3, Device384PatchClamp_prot_el07c_v07_fw_v03},     //   15,  2,  3 : 384-channel EL07c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07c_TemperatureControl, 4, Device384PatchClamp_prot_el07c_v08_fw_v04},     //   15,  2,  4 : 384-channel EL07c (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_TemperatureControl, 1, Device384PatchClamp_el07e_fw_v04},              //   15,  3,  1 : 384-channel EL07e (Analog V03, Motherboard V03, Mezzanine V04) /*! \note FCON fw version sbagliata, mantenere finchè c'è almeno un device in giro */
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_TemperatureControl, 4, Device384PatchClamp_el07e_fw_v04},              //   15,  3,  4 : 384-channel EL07e (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_TemperatureControl, 5, Device384PatchClamp_el07e_fw_v05},              //   15,  3,  5 : 384-channel EL07e (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_TemperatureControl, 6, Device384PatchClamp_el07e_fw_v06},              //   15,  3,  6 : 384-channel EL07e (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_TemperatureControl, 7, Device384PatchClamp_el07e_fw_v07},              //   15,  3,  7 : 384-channel EL07e (Analog V03, Motherboard V03, Mezzanine V04)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_MB03Mez05, 5, Device384PatchClamp_el07e_fw_v05},                       //   15,  4,  5 : 384-channel EL07e (Analog V03, Motherboard V03, Mezzanine V05)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_MB03Mez05, 6, Device384PatchClamp_el07e_fw_v06},                       //   15,  4,  6 : 384-channel EL07e (Analog V03, Motherboard V03, Mezzanine V05)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion16Patch_EL07e_DigitalTester_PCBV01, 1, Device16PatchClamp_el07e_digitalTesterfw_v01}, //   15,  5,  1 : 16-channel device consisting of a single 16-channels analog board
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion16Patch_EL07e_DigitalTester_PCBV01b, 1, Device16PatchClamp_el07e_digitalTesterfw_v01},//   15,  6,  1 : 16-channel device consisting of a single 16-channels analog board
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_MB03Mez05An05, 5, Device384PatchClamp_el07e_fw_v05},                   //   15,  7,  5 : 384-channel EL07e (Analog V05, Motherboard V03, Mezzanine V05)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_MB03Mez05An05, 6, Device384PatchClamp_el07e_fw_v06},                   //   15,  7,  6 : 384-channel EL07e (Analog V05, Motherboard V03, Mezzanine V05)
    {EmcrOpalKellyDevice::DeviceVersion384Patch, EmcrOpalKellyDevice::DeviceSubversion384Patch_EL07e_MB03Mez05An05, 7, Device384PatchClamp_el07e_fw_v07},                   //   15,  7,  7 : 384-channel EL07e (Analog V05, Motherboard V03, Mezzanine V05)
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardQC01a, 0, DeviceTestBoardQC01a},                                            //    6, 13,  0 : QC01a test board
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardQC01aExtVcm, 0, DeviceTestBoardQC01aExtVcm},                                //    6, 14,  0 : QC01a test board
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEL07a, 1, DeviceTestBoardEL07ab},                                           //    6, 17,  1 : EL07a test board
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEL07b, 1, DeviceTestBoardEL07ab},                                           //    6, 18,  1 : EL07b test board
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEL07c, 1, DeviceTestBoardEL07ce},                                           //    6, 19,  1 : EL07c test board
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEL07d, 1, DeviceTestBoardEL07d},                                            //    6, 20,  1 : EL07d test board
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEL07e, 1, DeviceTestBoardEL07ce},                                           //    6, 21,  1 : EL07e test board
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEl05c5TransSe, 1, DeviceTestBoardEL05c5TransSe},                            //    6, 23,  1 : EL05c5 test board configured with transistor feedback and single ended output
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEl05c5ResSe, 1, DeviceTestBoardEL05c5ResSe},                                //    6, 24,  1 : EL05c5 test board configured with resistive feedback and single ended output
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEl05c5TransDiff, 1, DeviceTestBoardEL05c5TransDiff},                        //    6, 25,  1 : EL05c5 test board configured with transistor feedback and differential output
    {EmcrOpalKellyDevice::DeviceVersionTestBoard, EmcrOpalKellyDevice::DeviceSubversionTestBoardEl05c5ResDiff, 1, DeviceTestBoardEL05c5ResDiff},                            //    6, 26,  1 : EL05c5 test board configured with resistive feedback and differential output
    {EmcrOpalKellyDevice::DeviceVersionPrototype, EmcrOpalKellyDevice::DeviceSubversion2x10MHz_FET_PCBV01, 1, Device2x10MHz_FET},                                           //  254, 25,  1 : 2x10MHz with controllable reference voltages
    {EmcrOpalKellyDevice::DeviceVersionPrototype, EmcrOpalKellyDevice::DeviceSubversion2x10MHz_FET_PCBV02, 1, Device2x10MHz_FET},                                           //  254, 26,  1 : 2x10MHz with controllable reference voltages
    {EmcrOpalKellyDevice::DeviceVersionPrototype, EmcrOpalKellyDevice::DeviceSubversion4x10MHz_PCBV02_FEStim_CH12, 1, Device4x10MHz_PCBV02_FEStim_CH12},                    //  254, 29,  1 : 4x10MHz with stimulus from front end on channels 1 and 2
    {EmcrOpalKellyDevice::DeviceVersionDemo, EmcrOpalKellyDevice::DeviceSubversionFakeOky, 1, DeviceOkLibLoadTestFake},
    {EmcrOpalKellyDevice::DeviceVersionDemo, EmcrOpalKellyDevice::DeviceSubversionFake384Ssn, 1, Device384Fake},
    {EmcrOpalKellyDevice::DeviceVersionDemo, EmcrOpalKellyDevice::DeviceSubversionFake384Patch, 1, Device384FakePatchClamp},
    {EmcrOpalKellyDevice::DeviceVersionDemo, EmcrOpalKellyDevice::DeviceSubversionFakeTbEl07, 1, DeviceTbEl07cdFake},
    {EmcrOpalKellyDevice::DeviceVersionDemo, EmcrOpalKellyDevice::DeviceSubversionFake4x10MHz, 1, Device4x10MHzFake},
    {EmcrOpalKellyDevice::DeviceVersionDemo, EmcrOpalKellyDevice::DeviceSubversionFake2x10MHz, 1, Device2x10MHzFake},
};

static OpalKellyDeviceManager * okManager = nullptr;
static int okManagerRequests = 0;

OpalKellyDeviceManager::OpalKellyDeviceManager(std::string deviceId) :
    OpalKelly::FrontPanelManager(),
    deviceId(deviceId) {

}

void OpalKellyDeviceManager::OnDeviceAdded(const char*) {

}

void OpalKellyDeviceManager::OnDeviceRemoved(const char* serial) {
    if (deviceId == serial) {
        deviceRemovedFlag = true;
    }
}

bool OpalKellyDeviceManager::isDeviceRemoved() {
    return deviceRemovedFlag;
}

EmcrOpalKellyDevice::EmcrOpalKellyDevice(std::string deviceId) :
    MessageDispatcher(deviceId) {

    rxRawBufferMask = OKY_RX_BUFFER_MASK;
    calibrationFileRequired = true;
}

EmcrOpalKellyDevice::~EmcrOpalKellyDevice() {
    this->disconnectDevice();
}

ErrorCodes_t EmcrOpalKellyDevice::detectDevices(
        std::vector <std::string> &deviceIds) {
    deviceIds.clear();

    ErrorCodes_t ret = Success;

    /*! okFrontPanel.dll is loaded only if an Opal Kelly device is plugged in:
     *  without Opal Kelly devices nothing is loaded and no error is reported */
    if (OkFrontPanelWrapper::isDevicePresent()) {
        if (!OkFrontPanelWrapper::load()) {
            ret = ErrorOkDriverNotFound;
        }
    }

    /*! Gets number of devices */
    int numDevs = 0;
    if (OkFrontPanelWrapper::isLoaded()) {
        bool devCountOk = getDeviceCount(numDevs);
        if (!devCountOk) {
            ret = ErrorListDeviceFailed;
            numDevs = 0;
        }
    }

    /*! Lists all serial numbers */
    for (int i = 0; i < numDevs; i++) {
        deviceIds.push_back(getDeviceSerial(i));
    }

    if (debugLevelEnabled(DebugLevelDevice)) {
        deviceIds.push_back("DEMO_384_SSN");
        deviceIds.push_back("DEMO_384_Patch");
        deviceIds.push_back("DEMO_TB_EL07cd");
        deviceIds.push_back("DEMO_4x10MHz");
        deviceIds.push_back("DEMO_2x10MHz");
        /*! Listed even if okFrontPanel.dll is missing: its purpose is to test that case */
        deviceIds.push_back(OKY_LIB_TEST_FAKE_ID);
    }

    if (!deviceIds.empty()) {
        return Success;
    }
    return (ret == Success) ? ErrorNoDeviceFound : ret;
}

ErrorCodes_t EmcrOpalKellyDevice::getDeviceInfo(std::string deviceId, unsigned int &deviceVersion, unsigned int &deviceSubVersion, unsigned int &fwMajor, unsigned int &fwMinor, unsigned int &fwPatch, std::vector <uint8_t> &userInfo) {
    OkProgrammer::InfoStruct_t tuple = EmcrOpalKellyDevice::getDeviceTuple(deviceId);

    deviceVersion = tuple.deviceVersion;
    deviceSubVersion = tuple.deviceSubVersion;
    fwMajor = tuple.fpgaFwVersion.major;
    fwMinor = tuple.fpgaFwVersion.minor;
    fwPatch = tuple.fpgaFwVersion.patch;
    userInfo = tuple.userInfo;

    if (deviceSubVersion == DeviceVersionUndefined) {
        return ErrorDeviceTypeNotRecognized;
    }

    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::getDeviceType(std::string deviceId, DeviceTypes_t &type) {
    unsigned int deviceVersion;
    unsigned int deviceSubVersion;
    unsigned int fwMajor;
    unsigned int fwMinor;
    unsigned int fwPatch;
    std::vector <uint8_t> userInfo;

    ErrorCodes_t ret = EmcrOpalKellyDevice::getDeviceInfo(deviceId, deviceVersion, deviceSubVersion, fwMajor, fwMinor, fwPatch, userInfo);
    if (ret != Success) {
        return ret; /*!< okFrontPanel.dll not available: the values above were not set */
    }

    bool deviceFound = false;
    for (unsigned int mappingIdx = 0; mappingIdx < deviceTupleMapping.size(); mappingIdx++) {
        if (deviceVersion == deviceTupleMapping[mappingIdx][0] &&
            deviceSubVersion == deviceTupleMapping[mappingIdx][1] &&
            fwMajor == deviceTupleMapping[mappingIdx][2]) {
            type = (DeviceTypes_t)deviceTupleMapping[mappingIdx][3];
            deviceFound = true;
            break;
        }
    }

    if (deviceFound) {
        return Success;
    }

    return ErrorDeviceTypeNotRecognized;
}

ErrorCodes_t EmcrOpalKellyDevice::getUserInfo(std::string deviceId, std::vector <uint8_t> &info) {
    unsigned int deviceVersion;
    unsigned int deviceSubVersion;
    unsigned int fwMajor;
    unsigned int fwMinor;
    unsigned int fwPatch;

    EmcrOpalKellyDevice::getDeviceInfo(deviceId, deviceVersion, deviceSubVersion, fwMajor, fwMinor, fwPatch, info);
    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::isDeviceSerialDetected(std::string deviceId) {
    ErrorCodes_t ret = Success;
    std::vector <std::string> deviceIds;
    ret = detectDevices(deviceIds);

    if (ret != Success) {
        return ret;
    }

    uint32_t deviceIdx = distance(deviceIds.begin(), find(deviceIds.begin(), deviceIds.end(), deviceId));

    if (deviceIdx == deviceIds.size()) {
        return ErrorDeviceNotFound;
    }
    return ret;
}

ErrorCodes_t EmcrOpalKellyDevice::isDeviceRecognized(std::string deviceId) {
    if (isDeviceSerialDetected(deviceId) != Success) {
        return ErrorDeviceNotFound;
    }

    DeviceTypes_t deviceType;

    if (EmcrOpalKellyDevice::getDeviceType(deviceId, deviceType) != Success) {
        return ErrorDeviceTypeNotRecognized;
    }

    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::connectDevice(std::string deviceId, MessageDispatcher * &messageDispatcher, std::string fwPath) {
    ErrorCodes_t ret = Success;
    if (messageDispatcher != nullptr) {
        return ErrorDeviceAlreadyConnected;
    }

    /*! Real devices create an okCFrontPanel and a FrontPanelManager: without okFrontPanel.dll the process
     *  would end (delay-load exception). The DEMO devices do not use the DLL and work without it,
     *  except DEMO_OK_LibLoadTest, which checks the DLL in its startCommunication. */
    if (!deviceId.starts_with("DEMO") && !OkFrontPanelWrapper::load()) {
        return ErrorOkDriverNotFound;
    }

    DeviceTypes_t deviceType;
    ret = EmcrOpalKellyDevice::getDeviceType(deviceId, deviceType);
    if (ret != Success) {
        return ErrorDeviceTypeNotRecognized;
    }

    messageDispatcher = nullptr;

    switch (deviceType) {
    case Device192Blm_el03c_mb02_mez03_fw_v01:
        messageDispatcher = new Emcr192Blm_EL03c_Mb02_Mez03_fw_v01(deviceId);
        break;

    case Device192Blm_el03c_mb02_mez03_fw_v02:
        messageDispatcher = new Emcr192Blm_EL03c_Mb02_Mez03_fw_v02(deviceId);
        break;

    case Device192Blm_el03c_mb02_mez03_fw_v03:
        messageDispatcher = new Emcr192Blm_EL03c_Mb02_Mez03_fw_v03(deviceId);
        break;

    case Device192Blm_el03c_mb02_mez03_fw_v04:
        messageDispatcher = new Emcr192Blm_EL03c_Mb02_Mez03_fw_v04(deviceId);
        break;

    case Device192Blm_el03c_mb02_mez03_fw_v05:
        messageDispatcher = new Emcr192Blm_EL03c_Mb02_Mez03_fw_v05(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v01:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v01(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v02:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v02(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v03:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v03(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v04:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v04(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v05:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v05(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v06:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v06(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v08:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v08(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez04_fw_v09:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez04_fw_v09(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez06_fw_v07:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez06_fw_v07(deviceId);
        break;

    case Device192Blm_el03c_mb03_mez06_fw_v09:
        messageDispatcher = new Emcr192Blm_EL03c_Mb03_Mez06_fw_v09(deviceId);
        break;

    case Device192Blm_el08b_mb03_mez06_fw_v09:
        messageDispatcher = new Emcr192Blm_EL08b_Mb03_Mez06_fw_v09(deviceId);
        break;

    case Device192Blm_el08b_mb02_mez03_fw_v09:
        messageDispatcher = new Emcr192Blm_EL08b_Mb02_Mez03_fw_v09(deviceId);
        break;

    case Device8Blm_el03c_digitalTester_fw_v01:
        messageDispatcher = new Emcr8Blm_EL03c_DigBrd_fw_v01(deviceId);
        break;

    case Device8Blm_el08b_digitalTester_fw_v01:
        messageDispatcher = new Emcr8Blm_EL08b_DigBrd_fw_v01(deviceId);
        break;

    case Device384Nanopores:
        messageDispatcher = new Emcr384NanoPores_V01(deviceId);
        break;

    case Device384Nanopores_SR7p5kHz:
        messageDispatcher = new Emcr384NanoPores_SR7p5kHz_V01(deviceId);
        break;

    case Device384PatchClamp_prot_v01_fw_v02:
        messageDispatcher = new Emcr384PatchClamp_prot_v01_fw_v02(deviceId);
        break;

    case Device384PatchClamp_prot_v04_fw_v03:
        messageDispatcher = new Emcr384PatchClamp_prot_v04_fw_v03(deviceId);
        break;

    case Device384PatchClamp_prot_v04_fw_v04:
        messageDispatcher = new Emcr384PatchClamp_prot_v04_fw_v04(deviceId);
        break;

    case Device384PatchClamp_prot_v04_fw_v05:
        messageDispatcher = new Emcr384PatchClamp_prot_v04_fw_v05(deviceId);
        break;

    case Device384PatchClamp_prot_v05_fw_v06:
        messageDispatcher = new Emcr384PatchClamp_prot_v05_fw_v06(deviceId);
        break;

    case Device384PatchClamp_prot_el07c_v06_fw_v02:
        messageDispatcher = new Emcr384PatchClamp_EL07c_prot_v06_fw_v02(deviceId);
        break;

    case Device384PatchClamp_prot_el07c_v07_fw_v03:
        messageDispatcher = new Emcr384PatchClamp_EL07c_prot_v07_fw_v03(deviceId);
        break;

    case Device384PatchClamp_prot_el07c_v08_fw_v04:
        messageDispatcher = new Emcr384PatchClamp_EL07c_prot_v08_fw_v04(deviceId);
        break;

    case Device384PatchClamp_el07e_fw_v04:
        messageDispatcher = new Emcr384PatchClamp_EL07e_fw_v04(deviceId);
        break;

    case Device384PatchClamp_el07e_fw_v05:
        messageDispatcher = new Emcr384PatchClamp_EL07e_fw_v05(deviceId);
        break;

    case Device384PatchClamp_el07e_fw_v06:
        messageDispatcher = new Emcr384PatchClamp_EL07e_fw_v06(deviceId);
        break;

    case Device384PatchClamp_el07e_fw_v07:
        messageDispatcher = new Emcr384PatchClamp_EL07e_fw_v07(deviceId);
        break;

    case Device16PatchClamp_el07e_digitalTesterfw_v01:
        messageDispatcher = new Emcr16PatchClamp_EL07e_DigBrd_fw_v01(deviceId);
        break;

    case Device384VoltageClamp_prot_v04_fw_v03:
        messageDispatcher = new Emcr384VoltageClamp_prot_v04_fw_v03(deviceId);
        break;

    case DeviceTestBoardEL07ab:
        messageDispatcher = new EmcrTestBoardEl07ab(deviceId);
        break;

    case DeviceTestBoardEL07ce:
        messageDispatcher = new EmcrTestBoardEl07c(deviceId);
        break;

    case DeviceTestBoardEL05c5TransSe:
        messageDispatcher = new EmcrTestBoardEl05c5TransistorFeSingleEndedOut(deviceId);
        break;

    case DeviceTestBoardEL05c5ResSe:
        messageDispatcher = new EmcrTestBoardEl05c5ResistiveFeSingleEndedOut(deviceId);
        break;

    case DeviceTestBoardEL05c5TransDiff:
        messageDispatcher = new EmcrTestBoardEl05c5TransistorFeDifferentialOut(deviceId);
        break;

    case DeviceTestBoardEL05c5ResDiff:
        messageDispatcher = new EmcrTestBoardEl05c5ResistiveFeDifferentialOut(deviceId);
        break;

    case DeviceTestBoardEL07d:
        messageDispatcher = new EmcrTestBoardEl07d(deviceId);
        break;

    case Device10MHz_SB_V01:
        messageDispatcher = new Emcr10MHzSB_V01(deviceId);
        break;

    case Device2x10MHz_PCBV01:
        messageDispatcher = new Emcr2x10MHz_PCBV01_V06(deviceId);
        break;

    case Device2x10MHz_PCBV02_FWV06:
        messageDispatcher = new Emcr2x10MHz_PCBV02_V06(deviceId);
        break;

    case Device4x10MHz_PCBV01:
        messageDispatcher = new Emcr4x10MHz_PCBV01_V03(deviceId);
        break;

    case Device4x10MHz_PCBV03:
        messageDispatcher = new Emcr4x10MHz_PCBV03_V04(deviceId);
        break;

    case Device4x10MHz_SB_PCBV01_FWV01:
        messageDispatcher = new Emcr4x10MHz_SB_PCBV01_V05(deviceId);
        break;

    case Device4x10MHz_SB_PCBV01_FWV02:
        messageDispatcher = new Emcr4x10MHz_SB_PCBV01_V06(deviceId);
        break;

    case Device2x10MHz_SB_PCBV02_FWV01_FEStim:
        messageDispatcher = new Emcr2x10MHz_SB_PCBV02_FEStim_V01(deviceId);
        break;

    case Device24x10MHz_Only8Ch_PCBV01_EL05c1:
        messageDispatcher = new Emcr24x10MHz_Only8Ch_EL05c1_PCBV01(deviceId);
        break;

    case Device24x10MHz_Only8Ch_PCBV01_EL05c2:
        messageDispatcher = new Emcr24x10MHz_Only8Ch_EL05c2_PCBV01(deviceId);
        break;

    case Device24x10MHz_Only8Ch_PCBV01_EL05c3:
        messageDispatcher = new Emcr24x10MHz_Only8Ch_EL05c3_PCBV01(deviceId);
        break;

    case Device24x10MHz_Only8Ch_PCBV01_EL05c4:
        messageDispatcher = new Emcr24x10MHz_Only8Ch_EL05c4_PCBV01(deviceId);
        break;

    case Device24x10MHz_PCBV01_EL05c12:
        messageDispatcher = new Emcr24x10MHz_EL05c12_PCBV01(deviceId);
        break;

    case Device32x10MHz_PCBV01_EL05c2:
        messageDispatcher = new Emcr32x10MHz_EL05c2_PCBV01(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c1:
        messageDispatcher = new Emcr24x10MHz_EL05c1_PCBV02(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c2:
        messageDispatcher = new Emcr24x10MHz_EL05c2_PCBV02(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c3:
        messageDispatcher = new Emcr24x10MHz_EL05c3_PCBV02(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c4:
        messageDispatcher = new Emcr24x10MHz_EL05c4_PCBV02(deviceId);
        break;

    case Device24x10MHz_PCBV01_EL05c34:
        messageDispatcher = new Emcr24x10MHz_EL05c34_PCBV01(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c1_FWV05:
        messageDispatcher = new Emcr24x10MHz_EL05c1_PCBV02_FWV05(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c2_FWV05:
        messageDispatcher = new Emcr24x10MHz_EL05c2_PCBV02_FWV05(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c3_FWV05:
        messageDispatcher = new Emcr24x10MHz_EL05c3_PCBV02_FWV05(deviceId);
        break;

    case Device24x10MHz_PCBV02_EL05c4_FWV05:
        messageDispatcher = new Emcr24x10MHz_EL05c4_PCBV02_FWV05(deviceId);
        break;

    case Device4x10MHz_QuadAnalog_PCBV01:
        messageDispatcher = new Emcr4x10MHz_QuadAnalog_PCBV01_V05(deviceId);
        break;

    case Device4x10MHz_QuadAnalog_PCBV01_DIGV01:
        messageDispatcher = new Emcr4x10MHz_QuadAnalog_PCBV01_DIGV01_V05(deviceId);
        break;

    case DeviceTestBoardQC01a:
        messageDispatcher = new EmcrQc01aTB_V01(deviceId);
        break;

    case DeviceTestBoardQC01aExtVcm:
        messageDispatcher = new EmcrQc01aTB_ExtVcm_V01(deviceId);
        break;

    case Device2x10MHz_FET:
        messageDispatcher = new Emcr2x10MHz_FET_SB_PCBV01_V01(deviceId);
        break;

    case Device4x10MHz_PCBV02_FEStim_CH12:
        messageDispatcher = new Emcr4x10MHz_SB_PCBV02_FEStim_Ch12_V01(deviceId);
        break;

    case Device384Fake:
        messageDispatcher = new Emcr384FakeNanopores(deviceId);
        break;

    case Device384FakePatchClamp:
        messageDispatcher = new Emcr384FakePatchClamp(deviceId);
        break;

    case DeviceTbEl07cdFake:
        messageDispatcher = new EmcrTestBoardEl07cdFake(deviceId);
        break;

    case Device4x10MHzFake:
        messageDispatcher = new Emcr4x10MHzFake(deviceId);
        break;

    case Device2x10MHzFake:
        messageDispatcher = new Emcr2x10MHzFake(deviceId);
        break;

    case DeviceOkLibLoadTestFake:
        messageDispatcher = new EmcrOkLibLoadTestFake(deviceId);
        break;

    default:
        return ErrorDeviceTypeNotRecognized;
    }

    if (messageDispatcher != nullptr) {
        ret = messageDispatcher->initialize(fwPath);
        std::vector <uint8_t> userInfo;
        EmcrOpalKellyDevice::getUserInfo(deviceId, userInfo);
        static_cast <EmcrOpalKellyDevice *> (messageDispatcher)->setUserInfo(userInfo);

        if (ret != Success) {
            messageDispatcher->deinitialize();
            delete messageDispatcher;
            messageDispatcher = nullptr;
        }
    }

    return ret;
}

ErrorCodes_t EmcrOpalKellyDevice::getDriverStatus(std::string &details) {
    details.clear();

    ErrorCodes_t ret = Success;
    if (!OkFrontPanelWrapper::isLoaded() && OkFrontPanelWrapper::isDevicePresent()) {
        /*! An Opal Kelly device is plugged in: okFrontPanel.dll is needed, try to load it */
        if (!OkFrontPanelWrapper::load()) {
            ret = ErrorOkDriverNotFound;
        }
    }
    /*! Always return the last loading error (e.g. after a failed connection of the test fake device) */
    details = OkFrontPanelWrapper::getLastLoadError();
    return ret;
}

ErrorCodes_t EmcrOpalKellyDevice::getUsbSpeedStatus(std::string deviceId, UsbSpeed_t &speed, std::string &details) {
    speed = UsbSpeedUnknown;
    details.clear();

    /*! The DEMO devices are not USB devices */
    if (deviceId.starts_with("DEMO")) {
        return ErrorFeatureNotImplemented;
    }

    /*! okCFrontPanel needs okFrontPanel.dll */
    if (!OkFrontPanelWrapper::load()) {
        return ErrorOkDriverNotFound;
    }

    /*! Opening the device does not configure the FPGA: the check is quick and changes nothing on the device.
     *  The result is not cached (unlike getDeviceTuple): the user can move the device to another port and check again. */
    okCFrontPanel okDev;
    if (okDev.OpenBySerial(deviceId) != okCFrontPanel::NoError) {
        return ErrorDeviceConnectionFailed; /*!< e.g. already opened by this or another application */
    }
    okTDeviceInfo info;
    okCFrontPanel::ErrorCode infoError = okDev.GetDeviceInfo(&info);
    okDev.Close();
    if (infoError != okCFrontPanel::NoError) {
        return ErrorDeviceConnectionFailed;
    }

    switch (info.usbSpeed) {
    case OK_USBSPEED_FULL:
        speed = UsbSpeedFull;
        break;

    case OK_USBSPEED_HIGH:
        speed = UsbSpeedHigh;
        break;

    case OK_USBSPEED_SUPER:
        speed = UsbSpeedSuper;
        break;

    default:
        /*! Speed not reported (OK_USBSPEED_UNKNOWN): nothing to warn about */
        return Success;
    }

    if (speed == UsbSpeedSuper) {
        return Success;
    }

    const std::string speedText = (speed == UsbSpeedFull ? "USB 1.1 Full Speed (12 Mb/s)" : "USB 2.0 High Speed (480 Mb/s)");
    details = "The device is connected at " + speedText + ". "
            "It needs a USB 3 SuperSpeed connection to acquire data reliably: "
            "connect it directly to a USB 3 port of the computer with a USB 3 cable, without hubs or extension cables.";
    return ErrorNotConnectedToUsb3;
}

ErrorCodes_t EmcrOpalKellyDevice::setCalibrationMode(bool) {
    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::okMoveCalibrationEepromToRams() {
    if (calibrationRamAddressCoder == nullptr) {
        return ErrorFeatureNotImplemented;
    }
    this->forceOutMessage();
    this->stackOutgoingMessage(txStatus, {TxTriggerReadCalEeprom, ResetIndifferent});
    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::okMoveCalibrationRamsToEeprom() {
    if (calibrationRamAddressCoder == nullptr) {
        return ErrorFeatureNotImplemented;
    }
    this->forceOutMessage();
    this->stackOutgoingMessage(txStatus, {TxTriggerWriteCalEeprom, ResetIndifferent});
    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::okSelectCalibrationRam(uint16_t ramIdx) {
    if (calibrationRamSelectorCoder == nullptr) {
        return ErrorFeatureNotImplemented;
    }
    calibrationRamSelectorCoder->encode(ramIdx, txStatus);
    this->stackOutgoingMessage(txStatus);
    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::okWriteCalibrationRam(uint16_t address, uint8_t value) {
    if (calibrationRamAddressCoder == nullptr) {
        return ErrorFeatureNotImplemented;
    }
    calibrationRamAddressCoder->encode(address, txStatus);
    calibrationRamValueCoder->encode(value, txStatus);
    this->stackOutgoingMessage(txStatus, {TxTriggerSetCalRam, ResetIndifferent});
    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::okReadCalibrationRam() {
    if (calibrationRamAddressCoder == nullptr) {
        return ErrorFeatureNotImplemented;
    }
    this->forceOutMessage();
    this->stackOutgoingMessage(txStatus, {TxTriggerGetCalRam, ResetIndifferent});
    return Success;
}

ErrorCodes_t EmcrOpalKellyDevice::getDeviceInfo(unsigned int &deviceVersion, unsigned int &deviceSubVersion, unsigned int &fwMajor, unsigned int &fwMinor, unsigned int &fwPatch) {
    std::vector <uint8_t> userInfo;
    return EmcrOpalKellyDevice::getDeviceInfo(deviceId, deviceVersion, deviceSubVersion, fwMajor, fwMinor, fwPatch, userInfo);
}

bool EmcrOpalKellyDevice::isDeviceConnected() {
    if (dev == nullptr) {
        return true; /* Fake device */
    }
    if (okManager == nullptr) {
        return false;
    }
    return !(okManager->isDeviceRemoved());
}

OkProgrammer::InfoStruct_t EmcrOpalKellyDevice::getDeviceTuple(std::string deviceId) {
    static std::unordered_map <std::string, OkProgrammer::InfoStruct_t> tupleCache;

    OkProgrammer::InfoStruct_t tuple;
    auto it = tupleCache.find(deviceId);
    if (it != tupleCache.end()) {
        return tupleCache[deviceId];
    }

    if (deviceId == OKY_LIB_TEST_FAKE_ID) {
        tuple.deviceVersion = DeviceVersionDemo;
        tuple.deviceSubVersion = DeviceSubversionFakeOky;
        tuple.fpgaFwVersion.major = 1;
        tuple.fpgaFwVersion.minor = 0;
        tuple.fpgaFwVersion.patch = 0;
        tuple.userInfo.clear();
    }
    else if (deviceId == "DEMO_384_SSN") {
        tuple.deviceVersion = DeviceVersionDemo;
        tuple.deviceSubVersion = DeviceSubversionFake384Ssn;
        tuple.fpgaFwVersion.major = 1;
        tuple.fpgaFwVersion.minor = 0;
        tuple.fpgaFwVersion.patch = 0;
        tuple.userInfo.clear();
    }
    else if (deviceId == "DEMO_384_Patch") {
        tuple.deviceVersion = DeviceVersionDemo;
        tuple.deviceSubVersion = DeviceSubversionFake384Patch;
        tuple.fpgaFwVersion.major = 1;
        tuple.fpgaFwVersion.minor = 0;
        tuple.fpgaFwVersion.patch = 0;
        tuple.userInfo.clear();
    }
    else if (deviceId == "DEMO_TB_EL07cd") {
        tuple.deviceVersion = DeviceVersionDemo;
        tuple.deviceSubVersion = DeviceSubversionFakeTbEl07;
        tuple.fpgaFwVersion.major = 1;
        tuple.fpgaFwVersion.minor = 0;
        tuple.fpgaFwVersion.patch = 0;
        tuple.userInfo.clear();
    }
    else if (deviceId == "DEMO_4x10MHz") {
        tuple.deviceVersion = DeviceVersionDemo;
        tuple.deviceSubVersion = DeviceSubversionFake4x10MHz;
        tuple.fpgaFwVersion.major = 1;
        tuple.fpgaFwVersion.minor = 0;
        tuple.fpgaFwVersion.patch = 0;
        tuple.userInfo.clear();
    }
    else if (deviceId == "DEMO_2x10MHz") {
        tuple.deviceVersion = DeviceVersionDemo;
        tuple.deviceSubVersion = DeviceSubversionFake2x10MHz;
        tuple.fpgaFwVersion.major = 1;
        tuple.fpgaFwVersion.minor = 0;
        tuple.fpgaFwVersion.patch = 0;
        tuple.userInfo.clear();
    }
    else {
        /*! OkProgrammer contains an okCFrontPanel: the DLL must be loaded before creating it */
        if (!OkFrontPanelWrapper::load()) {
            tuple.deviceVersion = DeviceVersionUndefined;
            tuple.deviceSubVersion = DeviceSubversionUndefined;
            tuple.fpgaFwVersion.major = 1;
            tuple.fpgaFwVersion.minor = 0;
            tuple.fpgaFwVersion.patch = 0;
            tuple.userInfo.clear();
            /*! Not cached: the DLL may become available later */
            return tuple;
        }

        OkProgrammer programmer;
        bool readOk = false;
        if (programmer.connect(deviceId, true)) {
            readOk = programmer.getDeviceInfo(tuple);
            programmer.connect(deviceId, false);
        }
        if (!readOk) {
            /*! Not cached: the device may be busy or disconnected only temporarily */
            OkInfo::setUndefined(tuple);
            return tuple;
        }
    }

    tupleCache[deviceId] = tuple;
    return tuple;
}

int32_t EmcrOpalKellyDevice::getDeviceIndex(std::string serial) {
    /*! Gets number of devices */
    int numDevs;
    bool devCountOk = getDeviceCount(numDevs);
    if (!devCountOk) {
        return -1;

    } else if (numDevs == 0) {
        return -1;
    }

    for (int index = 0; index < numDevs; index++) {
        std::string deviceId = getDeviceSerial(index);
        if (deviceId == serial) {
            return index;
        }
    }
    return -1;
}

std::string EmcrOpalKellyDevice::getDeviceSerial(uint32_t index) {
    std::string serial;
    int numDevs;
    getDeviceCount(numDevs);
    if (index < numDevs) {
        okCFrontPanel okDev;
        okDev.GetDeviceCount(); /*! Needed to update the serial numbers */
        serial = okDev.GetDeviceListSerial(index);
        return serial;

    } else {
        return "";
    }
}

bool EmcrOpalKellyDevice::getDeviceCount(int &numDevs) {
    /*! okCFrontPanel needs okFrontPanel.dll */
    if (!OkFrontPanelWrapper::isLoaded()) {
        numDevs = 0;
        return false;
    }
    okCFrontPanel okDev;
    numDevs = okDev.GetDeviceCount();
    return true;
}

ErrorCodes_t EmcrOpalKellyDevice::startCommunication(std::string fwPath) {
    /*! okFrontPanel.dll is already loaded: connectDevice checks it for every real device */
    if (dev == nullptr) {
        dev = std::make_unique <okCFrontPanel> ();
    }
    okCFrontPanel::ErrorCode error = dev->OpenBySerial(deviceId);

    if (error != okCFrontPanel::NoError) {
        return ErrorDeviceConnectionFailed;
    }
    /*! The USB speed is not checked here: the application checks it before connecting
     *  (MessageDispatcher::getUsbSpeedStatus) and lets the user choose */

    if (dev->IsFrontPanelEnabled()) {
        return Success;
    }
    return ErrorDeviceFwLoadingFailed;
}

ErrorCodes_t EmcrOpalKellyDevice::stopCommunication() {
    if (dev != nullptr && dev->IsOpen()) {
        dev->Close();
    }
    return Success;
}

void EmcrOpalKellyDevice::handleCommunicationWithDevice() {
    regs.reserve(txMaxRegs);

    std::unique_lock <std::mutex> txMutexLock(txMutex);
    txMutexLock.unlock();

    std::unique_lock <std::mutex> rxRawMutexLock(rxRawMutex);
    rxRawMutexLock.unlock();

    auto startWhileTime = std::chrono::steady_clock::now();
    auto lastTxTime = startWhileTime;

    bool waitingTimeForReadingPassed = false;
    bool anyOperationPerformed;
    parsingStatus = ParsingPreparing;

    while (!stopConnectionFlag) {
        anyOperationPerformed = false;

        /***********************\
         *  Data copying part  *
        \***********************/

        txMutexLock.lock();
        while (txMsgBufferReadLength > 0) {
            anyOperationPerformed = true;
            auto t = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast <std::chrono::microseconds> (t-lastTxTime).count() > 30) { /*! 30us is the time required by the 384 patch clamp device (the device with most registers), to stream all registers from the controller to the motherboard */
                this->sendCommandsToDevice();
                lastTxTime = t;
                txMsgBufferReadLength--;
                if (liquidJunctionControlPending && txMsgBufferReadLength == 0) {
                    /*! Let the liquid junction procedure know that all commands have been submitted, can be optimized by checking that there are no liquid junction commands pending */
                    liquidJunctionControlPending = false;
                }
            }
            else {
            }
        }
        txMutexLock.unlock();
        if (anyOperationPerformed) {
            txMsgBufferNotFull.notify_all();
        }

        /*! Avoid performing reads too early, might trigger Opal Kelly's API timeout */
        if (!waitingTimeForReadingPassed || resetStateFlag) {
            long long t = std::chrono::duration_cast <std::chrono::microseconds> (std::chrono::steady_clock::now()-startWhileTime).count();
            if (t > waitingTimeBeforeReadingData*1e6) {
                waitingTimeForReadingPassed = true;
                if (parsingStatus == ParsingPreparing) {
                    parsingStatus = ParsingParsing;
                    startWhileTime = std::chrono::steady_clock::now();
                }
            }
        }
        else {
#ifdef SPT_DISABLE_READ_FROM_DEVICE_AFTER_A_WHILE
            long long t = std::chrono::duration_cast <std::chrono::microseconds> (std::chrono::steady_clock::now()-startWhileTime).count();
            if (t > waitingTimeBeforeDisablingReadFromDeviceS*1e6) {
                rxRawBufferFull = true;
                return;
            }
#endif
            rxRawMutexLock.lock();
            if (rxRawBufferReadLength+okTransferSize <= OKY_RX_BUFFER_SIZE || rxRawBufferEmpty) {
                rxRawMutexLock.unlock();

                uint32_t bytesRead = this->readDataFromDevice();
                if (bytesRead != 0) {
                    anyOperationPerformed = true;
                }

                if (bytesRead <= INT32_MAX) {
                    rxRawMutexLock.lock();
                    rxRawBufferReadLength += bytesRead;
                    rxRawMutexLock.unlock();
                    rxRawBufferNotEmpty.notify_all();
#ifdef SPT_LOG_READ_FROM_DEVICE
                    speedTestLog(SpeedTestReadFromDevice, bytesRead);
#endif
                }
            }
            else {
                rxRawMutexLock.unlock();
                std::this_thread::yield();
            }
        }

        if (!anyOperationPerformed) {
            std::this_thread::sleep_for(std::chrono::microseconds(1));
        }
    }
}

void EmcrOpalKellyDevice::sendCommandsToDevice() {
    int writeTries = 0;

    bool notSentTxData;

    int wordsNum = txMsgToBeSentWords[txMsgBufferReadOffset].size();
    int regsNum = wordsNum/2;

    /*! Moving from 16 bits words to 32 bits registers (+= 2, /2, etc, are due to this conversion) */
    regs.resize(regsNum);
    for (uint32_t txDataBufferReadIdx = 0; txDataBufferReadIdx < wordsNum; txDataBufferReadIdx += 2) {
        regs[txDataBufferReadIdx/2].address = txMsgToBeSentWords[txMsgBufferReadOffset][txDataBufferReadIdx]/2;
        regs[txDataBufferReadIdx/2].data =
                ((uint32_t)txMsgBuffer[txMsgBufferReadOffset][txDataBufferReadIdx] +
                 ((uint32_t)txMsgBuffer[txMsgBufferReadOffset][txDataBufferReadIdx+1] << 16)); /*! Little endian */
    }
    TxTriggerType_t type = txMsgOption[txMsgBufferReadOffset].triggerType;
    switch (txMsgOption[txMsgBufferReadOffset].resetControl) {
    case ResetTrue:
        resetStateFlag = true;
        break;

    case ResetFalse:
        resetStateFlag = false;
        break;
    }

    txMsgBufferReadOffset = (txMsgBufferReadOffset+1) & TX_MSG_BUFFER_MASK;

    /******************\
     *  Sending part  *
    \******************/

    notSentTxData = true;
    writeTries = 0;
    while (notSentTxData && (writeTries++ < TX_MAX_WRITE_TRIES)) { /*! \todo FCON prevedere un modo per notificare ad alto livello e all'utente */
        if (!this->writeRegistersAndActivateTriggers(type)) {
            continue;
        }

        if (debugLevelEnabled(DebugLevelTx)) {
            for (uint16_t regIdx = 0; regIdx < regs.size(); regIdx++) {
                fprintf(txFid, "%04d:0x%08X ", regs[regIdx].address, regs[regIdx].data);
                if (regIdx % 16 == 15) {
                    fprintf(txFid, "\n");
                }
            }
            fprintf(txFid, "\n");

            switch (type) {
            case TxTriggerParameteresUpdated:
                fprintf(txFid, "TRIGGER REGISTERS\n");
                fflush(txFid);
                break;

            case TxTriggerStartProtocol:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER PROTOCOL\n");
                fflush(txFid);
                break;

            case TxTriggerSw:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER SW\n");
                fflush(txFid);
                break;

            case TxTriggerStartStateArray:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER STATE ARRAY\n");
                fflush(txFid);
                break;

            case TxTriggerZap:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER ZAP PULSE\n");
                fflush(txFid);
                break;

            case TxTriggerSingleChannelRamp:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER SINGLE CHANNEL RAMP\n");
                fflush(txFid);
                break;

            case TxTriggerReadCalEeprom:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER READ CALIBRATION EEPROM\n");
                fflush(txFid);
                break;

            case TxTriggerGetCalRam:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER GET CALIBRATION RAM\n");
                fflush(txFid);
                break;

            case TxTriggerSetCalRam:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER SET CALIBRATION RAM\n");
                fflush(txFid);
                break;

            case TxTriggerWriteCalEeprom:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER WRITE CALIBRATION EEPROM\n");
                fflush(txFid);
                break;

            case TxTriggerReadOnTime:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER READ ON TIME\n");
                fflush(txFid);
                break;

            case TxTriggerSpiSendCommand:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER SEND SPI COMMAND\n");
                fflush(txFid);
                break;

            case TxTriggerDebug1:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER DEBUG 1\n");
                fflush(txFid);
                break;

            case TxTriggerDebug2:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER DEBUG 2\n");
                fflush(txFid);
                break;

            case TxTriggerDebug3:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER DEBUG 3\n");
                fflush(txFid);
                break;

            case TxTriggerDebug4:
                fprintf(txFid, "TRIGGER REGISTERS\nTRIGGER DEBUG 4\n");
                fflush(txFid);
                break;
            }
        }

        notSentTxData = false;
    }
}

bool EmcrOpalKellyDevice::writeRegistersAndActivateTriggers(TxTriggerType_t type) {
    if (dev->WriteRegisters(regs) != okCFrontPanel::NoError) {
        return false;
    }
    switch (type) {
    case TxTriggerParameteresUpdated:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        break;

    case TxTriggerStartProtocol:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        dev->ActivateTriggerIn(OKY_START_PROTOCOL_TRIGGER_IN_ADDR, OKY_START_PROTOCOL_TRIGGER_IN_BIT);
        break;

    case TxTriggerSw:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        break;

    case TxTriggerStartStateArray:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_START_STATE_ARRAY_TRIGGER_IN_ADDR, OKY_START_STATE_ARRAY_TRIGGER_IN_BIT);
        break;

    case TxTriggerZap:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_ZAP_PULSE_TRIGGER_IN_ADDR, OKY_ZAP_PULSE_TRIGGER_IN_BIT);
        break;

    case TxTriggerSingleChannelRamp:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_SINGLE_CHANNEL_RAMP_TRIGGER_IN_ADDR, OKY_SINGLE_CHANNEL_RAMP_TRIGGER_IN_BIT);
        break;

    case TxTriggerReadCalEeprom:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_READ_CAL_EEPROM_TRIGGER_IN_ADDR, OKY_READ_CAL_EEPROM_TRIGGER_IN_BIT);
        break;

    case TxTriggerGetCalRam:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_GET_CAL_RAM_TRIGGER_IN_ADDR, OKY_GET_CAL_RAM_TRIGGER_IN_BIT);
        break;

    case TxTriggerSetCalRam:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_SET_CAL_RAM_TRIGGER_IN_ADDR, OKY_SET_CAL_RAM_TRIGGER_IN_BIT);
        break;

    case TxTriggerWriteCalEeprom:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_WRITE_CAL_EEPROM_TRIGGER_IN_ADDR, OKY_WRITE_CAL_EEPROM_TRIGGER_IN_BIT);
        break;

    case TxTriggerReadOnTime:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_READ_ON_TIME_TRIGGER_IN_ADDR, OKY_READ_ON_TIME_TRIGGER_IN_BIT);
        break;

    case TxTriggerSpiSendCommand:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_SPI_SEND_COMMAND_TRIGGER_IN_ADDR, OKY_SPI_SEND_COMMAND_TRIGGER_IN_BIT);
        break;

    case TxTriggerDebug1:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_DEBUG_1_TRIGGER_IN_ADDR, OKY_DEBUG_1_TRIGGER_IN_BIT);
        break;

    case TxTriggerDebug2:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_DEBUG_2_TRIGGER_IN_ADDR, OKY_DEBUG_2_TRIGGER_IN_BIT);
        break;

    case TxTriggerDebug3:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_DEBUG_3_TRIGGER_IN_ADDR, OKY_DEBUG_3_TRIGGER_IN_BIT);
        break;

    case TxTriggerDebug4:
        dev->ActivateTriggerIn(OKY_REGISTERS_CHANGED_TRIGGER_IN_ADDR, OKY_REGISTERS_CHANGED_TRIGGER_IN_BIT);
        std::this_thread::sleep_for(std::chrono::microseconds(100));
        dev->ActivateTriggerIn(OKY_DEBUG_4_TRIGGER_IN_ADDR, OKY_DEBUG_4_TRIGGER_IN_BIT);
        break;
    }
    return true;
}

uint32_t EmcrOpalKellyDevice::readDataFromDevice() {
    /*! Declare variables to manage buffers indexing */
    uint32_t bytesRead; /*!< Bytes read during last transfer from Opal Kelly */
    static uint32_t totalRawBytesLogged = 0;

    /******************\
     *  Reading part  *
    \******************/

    /*! Read the data */
    bytesRead = dev->ReadFromBlockPipeOut(OKY_RX_PIPE_ADDR, OKY_RX_BLOCK_SIZE, okTransferSize, rxRawBuffer+rxRawBufferWriteOffset);

    if (bytesRead > INT32_MAX) {
        if (bytesRead == ok_Timeout || bytesRead == ok_Failed) {
            /*! The device cannot recover from timeout condition */
            dev->Close();
            std::this_thread::sleep_for (std::chrono::milliseconds(1000));
            txStatus->allChanged();
            this->sendCommands();
            dev->OpenBySerial(deviceId);
        }
        std::this_thread::sleep_for (std::chrono::milliseconds(100));
    }
    else {
        if (debugLevelEnabled(DebugLevelRxRaw)) {
            fwrite(rxRawBuffer+rxRawBufferWriteOffset, sizeof(rxRawBuffer[0]), bytesRead, rxRawFid);
            fflush(rxRawFid);
            totalRawBytesLogged += bytesRead;
            if (totalRawBytesLogged > 0x40000000) {
                this->closeDebugFiles(DebugLevelRxRaw);
                this->createDebugFiles(DebugLevelRxRaw);
                totalRawBytesLogged = 0;
            }
        }

        if (rxRawBufferWriteOffset+bytesRead > OKY_RX_BUFFER_SIZE) {
            for (uint32_t idx = 0; idx < rxRawBufferWriteOffset+bytesRead-OKY_RX_BUFFER_SIZE; idx++) {
                rxRawBuffer[idx] = rxRawBuffer[OKY_RX_BUFFER_SIZE+idx];
            }
        }

        rxRawBufferWriteOffset = (rxRawBufferWriteOffset+bytesRead) & rxRawBufferMask;
    }
    /*! Update buffer writing point */
    return bytesRead;
}

void EmcrOpalKellyDevice::parseDataFromDevice() {
    RxParsePhase_t rxParsePhase = RxParseLookForHeader;

    rxRawBufferReadOffset = 0;
    rxSyncWordSize = 0;
    auto temp = rxSyncWord;
    while (temp > 0) {
        temp >>= 8;
        rxSyncWordSize++;
    }
    uint32_t rxOffsetLengthSize = 2*RX_WORD_SIZE;
    uint32_t rxFrameOffset; /*!< Offset of the current frame */
    uint16_t rxWordOffset; /*!< Offset of the first word in the received frame */
    uint16_t rxWordsLength; /*!< Number of words in the received frame */
    uint32_t rxDataBytes; /*!< Number of bytes in the received frame */
    uint32_t rxCandidateHeader;
    int32_t dataLossCount = INT32_MIN; /*!< No data loss at the start of parsing */

    bool notEnoughRxData;

    /******************\
     *  Parsing part  *
    \******************/

    std::unique_lock <std::mutex> rxRawMutexLock(rxRawMutex);
    rxRawMutexLock.unlock();

#ifdef SPT_DISABLE_PARSE_DATA_AFTER_A_WHILE
    auto startWhileTime = std::chrono::steady_clock::now();
#endif

    while (!stopConnectionFlag) {
#ifdef SPT_DISABLE_PARSE_DATA_AFTER_A_WHILE
        long long t = std::chrono::duration_cast <std::chrono::microseconds> (std::chrono::steady_clock::now()-startWhileTime).count();
        if (t > waitingTimeBeforeDisablingParseDataS*1e6) {
            rxRawMutexLock.lock();
            rxRawBufferEmpty = true;
            return;
        }
#endif
        rxRawMutexLock.lock();
        /*! Since OKY_RX_BLOCK_SIZE bytes are obtained at least from the opal kelly, wait that at least these many are available,
         *  Otherwise it means that no reads from the Opal kelly took place. */
        while (rxRawBufferReadLength < (uint32_t)OKY_RX_BLOCK_SIZE && !stopConnectionFlag && !rxRawBufferFull) {
            rxRawBufferNotEmpty.wait_for(rxRawMutexLock, std::chrono::milliseconds(3));
        }
        if (!rxRawBufferFull) {
            maxRxRawBytesRead = rxRawBufferReadLength;
        }
        else {
            maxRxRawBytesRead = OKY_RX_BUFFER_SIZE;
        }
        rxRawBytesAvailable = maxRxRawBytesRead;
        rxRawMutexLock.unlock();
        if (stopConnectionFlag) {
            break;
        }

        /*! Compute the approximate number of available packets */
        notEnoughRxData = false;

        while (!notEnoughRxData) {
            switch (rxParsePhase) {
            case RxParseLookForHeader:
                /*! Look for header */
                if (rxRawBytesAvailable < rxSyncWordSize) {
                    notEnoughRxData = true;
                }
                else {
                    rxFrameOffset = rxRawBufferReadOffset;
                    /*! Check byte by byte if the buffer contains a sync word (frame header) */
                    if (rxSyncWordSize == 2) {
                        rxCandidateHeader = popUint16FromRxRawBuffer();
                    }
                    else {
                        rxCandidateHeader = popUint32FromRxRawBuffer();
                    }
                    if (rxCandidateHeader == rxSyncWord) {
                        /*! If all the bytes match the sync word move rxSyncWordSize bytes ahead and look for the message length */
                        rxParsePhase = RxParseLookForLength;
                    }
                    else {
                        /*! If not all the bytes match the sync word restore all but one of the removed bytes and recheck */
                        rxRawBufferReadOffset = (rxRawBufferReadOffset-rxSyncWordSize+1) & rxRawBufferMask;
                        rxRawBytesAvailable += rxSyncWordSize-1;
                        dataLossCount++;
                    }
                }
                break;

            case RxParseLookForLength:
                /*! Look for length */
                if (rxRawBytesAvailable < rxOffsetLengthSize) {
                    notEnoughRxData = true;

                } else {
                    /*! Offset of the words received */
                    rxWordOffset = popUint16FromRxRawBuffer();

                    /*! Number of the words received */
                    rxWordsLength = popUint16FromRxRawBuffer();

                    rxDataBytes = rxWordsLength*RX_WORD_SIZE;

                    if (rxDataBytes > maxInputDataLoadSize) {
                        /*! Too many bytes to be read, restarting looking for a sync word from the previous one */
                        rxRawBufferReadOffset = (rxFrameOffset+rxSyncWordSize) & rxRawBufferMask;
                        /*! Offset and length are discarded, so add the corresponding bytes back */
                        rxRawBytesAvailable += rxOffsetLengthSize;
                        if (debugLevelEnabled(DebugLevelRx)) {
                            /*! aggiungere printata di debug se serve */
                        }
                        rxParsePhase = RxParseLookForHeader;

                    } else {
                        rxParsePhase = RxParseCheckNextHeader;
                    }
                }
                break;

            case RxParseCheckNextHeader:
                /*! Check that after the frame end there is a valid header */
                if (rxRawBytesAvailable < rxDataBytes+rxSyncWordSize) {
                    notEnoughRxData = true;
                }
                else {
                    if (rxSyncWordSize == 2) {
                        rxCandidateHeader = readUint16FromRxRawBuffer(rxDataBytes);
                    }
                    else {
                        rxCandidateHeader = readUint32FromRxRawBuffer(rxDataBytes);
                    }

                    if (rxCandidateHeader == rxSyncWord) {
                        /*! valid frame data and reset rxDataLoss */
                        frameManager->storeFrameDataLoss(dataLossCount);
                        dataLossCount = 0;

                        frameManager->storeFrameData(rxWordOffset, rxWordsLength);

                        rxFrameOffset = rxRawBufferReadOffset;
                        /*! remove the bytes that were not popped to read the next header */
                        rxRawBufferReadOffset = (rxRawBufferReadOffset+rxSyncWordSize) & rxRawBufferMask;
                        rxRawBytesAvailable -= rxSyncWordSize;

                        rxParsePhase = RxParseLookForLength;
                    }
                    else {
                        /*! Sync word not found, restart looking from the previous sync word */
                        rxRawBufferReadOffset = (rxFrameOffset+rxSyncWordSize) & rxRawBufferMask;
                        /*! Offset and length are discarded, so add the corresponding bytes back */
                        rxRawBytesAvailable += rxOffsetLengthSize;
                        rxParsePhase = RxParseLookForHeader;
                        dataLossCount += 1;
                    }
                }
                break;
            }
        }

        rxRawMutexLock.lock();
        if (!rxRawBufferFull) {
            rxRawBufferReadLength -= maxRxRawBytesRead-rxRawBytesAvailable;
        }
        rxRawMutexLock.unlock();
        rxRawBufferNotFull.notify_all();
    }
    parsingStatus = ParsingNone;
}

ErrorCodes_t EmcrOpalKellyDevice::initializeMemory() {
    rxRawBuffer = new (std::nothrow) uint8_t[OKY_RX_EXTENDED_BUFFER_SIZE];
    if (rxRawBuffer == nullptr) {
        this->deinitializeMemory();
        return ErrorMemoryInitialization;
    }

    rxRawBuffer16 = (uint16_t *)rxRawBuffer;

    /*! The device monitor (FrontPanelManager) uses okFrontPanel.dll: only for real devices */
    if (dev != nullptr && okManagerRequests == 0) {
        okManager = new OpalKellyDeviceManager(deviceId);
        monitoringThread = std::thread(&EmcrOpalKellyDevice::monitoringLoop, this);
        okManagerRequests++;
    }

    return MessageDispatcher::initializeMemory();
}

void EmcrOpalKellyDevice::deinitializeMemory() {
    if (rxRawBuffer != nullptr) {
        delete [] rxRawBuffer;
        rxRawBuffer = nullptr;
    }
    rxRawBuffer16 = nullptr;

    /*! Fake devices never create the device monitor: they must not stop the one of a real device */
    if (dev != nullptr && okManager != nullptr) {
        okManagerRequests--;
        if (okManagerRequests == 0) {
            okManager->ExitMonitorLoop();
            monitoringThread.join();
            delete okManager;
            okManager = nullptr;
        }
    }

    MessageDispatcher::deinitializeMemory();
}

void EmcrOpalKellyDevice::computeDataReadPolicy() {
    double idealTransferSize = OKY_RX_TRANSFER_TIME_GOAL*samplingRate.getNoPrefixValue()*(double)(totalChannelsNum*RX_WORD_SIZE);
    uint32_t idealExp = LOG2((uint32_t)idealTransferSize)+1; /*! cast to integer followed by +1 is a simplified ceil() function. */

    std::unique_lock <std::mutex> rxRawMutexLock(rxRawMutex);
    okTransferSize = 1 << clip(idealExp, OKY_RX_TRANSFER_MIN_EXP, OKY_RX_TRANSFER_MAX_EXP);
}

void EmcrOpalKellyDevice::monitoringLoop() {
    okManager->StartMonitoring();
    okManager->EnterMonitorLoop();
    okManager->StopMonitoring();
}

void EmcrOpalKellyDevice::setUserInfo(std::vector <uint8_t> userInfo) {
    return;
}
