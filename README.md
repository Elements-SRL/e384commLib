# REQUIREMENTS
Compatibility has been verified for the following systems:
- Windows 10+

Note: Elements only provides free support for Windows 11+.

# Prebuilt Binaries
Prebuilt versions of the library are available in the [Releases](https://github.com/Elements-SRL/er4CommLib/releases) section.

Each release archive contains:
- **C++ static library** (compiled binaries and headers)
- **LabVIEW wrapper** (`e384commlib_labview.dll` and headers): see [Using the library from LabVIEW](#using-the-library-from-labview)

## C++
e384commlib requires c++20 or newer.

# BUILD
## Toolchain
Elements builds the er4commlib statically using Qt Creator with the Qt libraries 6.7.3 and MSVC 2022 [Qt Community](https://www.qt.io/download-dev)

Note: the Qt Libraries are not used. Qt Creator is used just to compile on different platforms seamlessly.

Building requires CMake 3.27 or newer and Windows x64.

## Drivers
Install EMCR to make sure all the needed drivers are correctly installed [elements-ic.com](https://elements-ic.com/downloads/).
Expect in future relases a driver only installer to be provided.

## Dependencies
The e384commlib requires the following libraries:
- `ftdi_utils` 1.10.0 or newer for the handling of FTDI based devices [here](https://github.com/Elements-SRL/ftdi_utils/): it loads the FTDI libraries (FTD2XX.dll, MPSSE.dll) at runtime, only when an FTDI device is used. Only the libMPSSE headers are needed to build. It also provides the decoder of the device info of both FTDI and Opal Kelly devices (see [Device identification](#device-identification)).
- `okFrontPanel.dll` as part of FrontPanel driver for the handling of Opal Kelly based devices: linked with /DELAYLOAD (MSVC) and loaded only when an Opal Kelly device is used [visit opalkelly.com](https://pins.opalkelly.com/downloads?ucacid=1617031807.247011)
- `e384_cyusb.dll` for the handling of UDB devices (Cypress FX3): loaded at runtime, only when a UDB device is used. It is not needed to build the e384commlib, and the EZ-USB FX3 SDK is not needed either.
- `toml++` for toml files parsing [here](https://github.com/marzer/tomlplusplus/)
- `Iir1` 1.11.1 or newer 1.x for the design of the raw data filters [here](https://github.com/berndporr/iir1) (MIT license, see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)): linked statically (`iir::iir_static`), installed separately and found through `IIR1_PATH`.

### Building Iir1
Build Iir1 with the same compiler and runtime (MSVC x64, /MD and /MDd) and install both configurations in the same prefix. From the Iir1 sources (tag `1.11.1`), in an x64 Native Tools prompt:
```
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=C:/ElemLibraries/iir1 -DIIR1_BUILD_TESTING=OFF -DIIR1_BUILD_DEMO=OFF -DIIR1_INSTALL_STATIC=ON
cmake --build build-release && cmake --install build-release
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_DEBUG_POSTFIX=d -DCMAKE_INSTALL_PREFIX=C:/ElemLibraries/iir1 -DIIR1_BUILD_TESTING=OFF -DIIR1_BUILD_DEMO=OFF -DIIR1_INSTALL_STATIC=ON
cmake --build build-debug && cmake --install build-debug
```
Then set `IIR1_PATH` to the install prefix (e.g. `C:\ElemLibraries\iir1\`). A Visual Studio generator works as well: build and install the Release and Debug configurations, keeping `CMAKE_DEBUG_POSTFIX=d`.

### Raw data filters (e384filters)
The raw data filter of the library is implemented by the static library `e384filters` (headers in `include/e384filters/`), built and installed together with the e384commlib and exported as `e384commlib::e384filters`. It designs Butterworth low pass and high pass filters (order 1 to 8) with Iir1 and runs them on many channels at once with an AVX2 kernel, selected at runtime, with a scalar fallback for CPUs without AVX2.
An application can link it to apply exactly the same filters to its own data:
```cmake
find_package(e384commlib CONFIG REQUIRED)   # also finds Iir1 through IIR1_PATH
target_link_libraries(myApp PRIVATE e384commlib::e384commlib)   # e384filters comes with it
# or, for the filters only:
target_link_libraries(myApp PRIVATE e384commlib::e384filters)
```
```cpp
#include "e384filters/e384filters.h"
e384filters::FilterDesign design;
design.response = e384filters::FilterResponse::LowPass;
design.order = 4;
design.sampleRateHz = 200.0e3;
design.cutoffHz = 10.0e3;
std::vector <e384filters::Biquad> sections;
e384filters::designSos(design, sections);
e384filters::MultiChannelIir filter;
filter.configure(channelsNum, {{0, channelsNum, sections}});
filter.process(in, out, framesNum); // interleaved int16 or float data, in place allowed
```

Changes of the raw data filter with respect to the versions before e384filters:
- the cut-off frequency is pre-warped (bilinear transform with pre-warping): with the default 1st order the response differs only near fs/2, by a few LSB on real data;
- when downsampling, the anti-alias filter is a 4th order Butterworth low pass (it was 1st order) at the same cut-off frequency, SR/4 after decimation; a user filter with a lower cut-off frequency is applied with its own order instead;
- the filtered output saturates to the int16 range instead of wrapping around, and it is rounded half to even;
- the order can be selected with `setRawDataFilter(cutoffFrequency, lowPassFlag, order, activeFlag)` (maximum given by `getMaxRawDataFilterOrderFeature`); the 3-argument overload is 1st order, as before.

### Tests and benchmark
- `-DE384COMMLIB_BUILD_TESTS=ON` builds the tests; run them with `ctest --test-dir <build dir> --output-on-failure`. `md_regression` compares the acquisition data path with golden outputs captured with the previous implementation (`tests/golden`). `okinfo_tests` checks the interpretation of the Opal Kelly info sector (no device needed).
- `-DE384COMMLIB_BUILD_BENCHMARKS=ON` builds `bench_filters` (run it from a Release build).

The vendor libraries (FTD2XX.dll, MPSSE.dll, okFrontPanel.dll, e384_cyusb.dll) are searched in this order:
1. the folder of the module that contains the e384commlib (the executable, or e384commlib_labview.dll for the LabVIEW wrapper);
2. `<Program Files>\Elements\Libraries`, the folder of the Elements driver installer;
3. only `okFrontPanel.dll`: `<Program Files>\Opal Kelly\FrontPanelUSB\API\lib\x64`, the folder of the FrontPanel driver installer;
4. System32 (for the FTDI libraries, the folder of the executable of the process is searched just before it).

The first copy found is used: a copy that is found but cannot be loaded is reported as an error, the next folders are not tried. The PATH is never used.

## Environment variables
The CMake project finds the dependencies through these environment variables:
- `FRONT_PANEL_PATH`: FrontPanel SDK
- `TOML_PP_PATH`: toml++
- `FTDI_UTILS_PATH`: installed ftdi_utils
- `LIBMPSSE_PATH`: libMPSSE (headers only, needed by ftdi_utils)
- `IIR1_PATH`: installed Iir1 (also needed by the applications that use `find_package(e384commlib)`)
- `LABVIEW_TO_C_PATH`: LabVIEW headers (only with `-DBUILD_FOR_LABVIEW=ON`)
- `E384COMMLIB_PATH`: install folder (optional)

# Using the library from LabVIEW
The LabVIEW wrapper `e384commlib_labview.dll` exposes the e384commlib as C functions, declared in `e384commlib_labview.h`. Call them from LabVIEW with a Call Library Function Node (calling convention: C).

## Digital filter
`setDigitalFilter` and `setDigitalFilterVec` set a 1st order Butterworth filter. `setDigitalFilterWithOrder` and `setDigitalFilterWithOrderVec` take also the order, from 1 to the value returned by `getMaxDigitalFilterOrder` (8); a different order returns `ErrorValueOutOfRange`. When the downsampling is active the filter is low pass, and the anti-alias filter (4th order, cut-off SR/4) is used when the selected cut-off frequency is not lower. Iir1 is linked statically: no additional DLL is needed.

## Requirements
- Windows 10+ x64 and LabVIEW 64-bit (LabVIEW 32-bit is not supported).
- Microsoft Visual C++ Redistributable 2015-2022 x64.
- The USB drivers of the device: install EMCR [elements-ic.com](https://elements-ic.com/downloads/).
- The vendor library of the device family, see below.

## Vendor libraries
`e384commlib_labview.dll` does not contain the vendor libraries and the release archive does not include them. Each device family needs its own library, loaded only when a device of that family is used:

| Device family | Libraries |
|---|---|
| FTDI based devices | `FTD2XX.dll` and `MPSSE.dll` |
| UDB devices (Cypress FX3) | `e384_cyusb.dll` |
| Opal Kelly based devices | `okFrontPanel.dll` |

Elements provides these libraries together with the devices: contact Elements support if you do not have them.

Put them **in `<Program Files>\Elements\Libraries`** (shared by all the programs that use the e384commlib) **or in the same folder as `e384commlib_labview.dll`**, which has the precedence. Two libraries are usually already found without copies: `FTD2XX.dll`, installed in System32 by the FTDI driver, and `okFrontPanel.dll`, in the folder of the FrontPanel driver installer.
The PATH is not used: a library that is only in a folder listed in the PATH is not found.

When you build a LabVIEW application (Application Builder), either install the vendor libraries in `<Program Files>\Elements\Libraries` on the target PC, or add them to the build and give them the same destination folder as `e384commlib_labview.dll` (by default the `data` folder).

`e384commlib_labview.dll` is loaded by LabVIEW even if the vendor libraries are missing. In this case the devices of that family are not listed by `detectDevices`, and `connectDevice` returns one of the error codes below.

## Checking the vendor libraries
These functions tell why a plugged in device is not listed. They do not need a connected device:

| Function | Device family | Error code if the library cannot be loaded |
|---|---|---|
| `getFtdiDriverStatus` | FTDI based | `ErrorFtdiDriverNotFound` (0x10004) |
| `getCyUsbDriverStatus` | UDB (Cypress FX3) | `ErrorCyUsbDriverNotFound` (0x10005) |
| `getOkDriverStatus` | Opal Kelly based | `ErrorOkDriverNotFound` (0x10006) |

Each function returns Success when no device of its family is plugged in, or when the library is loaded. The `details` output describes the last loading error (empty if none).

Recommended sequence:
1. Call `detectDevices`.
2. If an expected device is not listed, call the three functions above and show the `details` of the ones that do not return Success.

## Troubleshooting
| `details` contains | Cause | Fix |
|---|---|---|
| `not found in <folders>` | The library is missing | Copy it to one of the listed folders |
| `cannot load <full path>: error 126` | The library is there, but a library it needs is missing | Install the Visual C++ Redistributable 2015-2022 x64 |
| `does not export`, `has version` or `has API version` | The library is too old or does not match this release | Use the library provided by Elements for this release |

## Device identification
FTDI and Opal Kelly devices are recognized from the tuple (product version, product subversion, fw version) stored in their info memory. Since 0.52.0 two layouts are read, in this order:

1. the **"ELNF" info block**, layout 1, written by nvmtool (peripheralGUI, format in `docs/info-format.md` there), decoded by `InfoLayout::decode()` of ftdi_utils 1.10.0 for both device families;
2. the **legacy layout**, as before:
   - FTDI: EEPROM words `0x74` (version, subversion) and `0x75` (fw major). Read by ftdi_utils (`FtdiEeprom56`), after any result other than a valid block;
   - Opal Kelly: six u16 at offset 0 of the info sector (`0x100000`). Read only when the sector **does not start with the magic**. When the magic is there but the block is not valid (CRC, layout version, ...), the legacy info no longer exists and the device is reported as not recognized.

The device type tables compare the fw **major** only; `getDeviceInfo` returns also the minor and patch read from the block (0 for the FTDI devices with the legacy info). `userInfo` (Opal Kelly, `0x108000`) is read as before with both layouts.

The tuple of a device is cached only when it was read: a device busy, disconnected or without its vendor library is read again at the next call.

## Testing without a device
Create an empty file named `e384_DEMO.pls` in your user folder (`%USERPROFILE%`) and restart LabVIEW (the file is checked only once, when the library is first used). `detectDevices` then lists also some demo devices, among them these test devices, which only check that the vendor library can be loaded (they produce no data):
- `DEMO_FTDI_LibLoadTest`: FTD2XX.dll and MPSSE.dll
- `DEMO_CYUSB_LibLoadTest`: e384_cyusb.dll
- `DEMO_OK_LibLoadTest`: okFrontPanel.dll

`connectDevice` succeeds if the library is found, otherwise it returns the error code of the family and the matching function above gives the details. When you are done, delete `e384_DEMO.pls` and restart LabVIEW.
