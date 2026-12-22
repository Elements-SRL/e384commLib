#include "cyusbwrapper.h"

#include <atomic>
#include <filesystem>
#include <mutex>
#include <vector>

#ifdef _WIN32
#include "libraryloader.h"
#endif

namespace {

/*! \brief Pointers to the functions of e384_cyusb.dll.
 *  The type of each pointer is taken from e384_cyusb.h with decltype: if a parameter changes in
 *  the header, the pointer type changes with it. decltype does not use the function, so the
 *  linker does not need e384_cyusb.lib. */
struct CyUsbFunctions {
    decltype(::cyw_api_version) *apiVersion = nullptr;
    decltype(::cyw_status_string) *statusString = nullptr;
    decltype(::cyw_device_count) *deviceCount = nullptr;
    decltype(::cyw_device_info) *deviceInfo = nullptr;
    decltype(::cyw_fx3_load_fw_if_bootloader) *fx3LoadFwIfBootloader = nullptr;
    decltype(::cyw_open) *open = nullptr;
    decltype(::cyw_close) *close = nullptr;
    decltype(::cyw_bulk_config) *bulkConfig = nullptr;
    decltype(::cyw_bulk_read) *bulkRead = nullptr;
    decltype(::cyw_bulk_write) *bulkWrite = nullptr;
    decltype(::cyw_bulk_abort) *bulkAbort = nullptr;
    decltype(::cyw_bulk_reset) *bulkReset = nullptr;
    decltype(::cyw_vendor_request) *vendorRequest = nullptr;
    decltype(::cyw_last_status) *lastStatus = nullptr;
    decltype(::cyw_last_error_message) *lastErrorMessage = nullptr;
};

/*! Written only once, under loadMutex, before loadedFlag becomes true.
 *  After that it is only read: no lock is needed to call the functions. */
CyUsbFunctions functions;

/*! true once the DLL is loaded and checked. Never goes back to false:
 *  the DLL is not unloaded, the function pointers stay valid. */
std::atomic <bool> loadedFlag(false);

/*! Serializes load() and protects lastLoadError */
std::mutex loadMutex;
std::string lastLoadError;

#ifdef _WIN32

/*! IDs from the Elements CyUSB3 INF (cyusb3.inf), as they appear in the USB instance ids */
constexpr const wchar_t * ElementsVidPattern = L"VID_3523";              /*!< Elements UDB devices, any PID */
constexpr const wchar_t * Fx3BootloaderPattern = L"VID_04B4&PID_00F3";  /*!< FX3 bootloader, used to load the firmware */

constexpr const wchar_t * DllName = L"e384_cyusb.dll";

/*! Loads e384_cyusb.dll: first next to the module of e384commLib, then from the Elements libraries
 *  folder, then from System32 (see LibraryLoader::defaultFolders and loadFromFolders).
 *  On failure returns nullptr and writes the reason in error. */
HMODULE openDll(std::string &error) {
    return LibraryLoader::loadFromFolders(DllName, LibraryLoader::defaultFolders(), error);
}

/*! Resolves one function. If it is missing, appends its name to missingNames. */
template <typename Function>
void resolve(HMODULE module, const char *name, Function * &pointer, std::string &missingNames) {
    /*! Through void* to convert the generic FARPROC into the typed pointer */
    void *address = reinterpret_cast <void *> (GetProcAddress(module, name));
    pointer = reinterpret_cast <Function *> (address);
    if (pointer == nullptr) {
        missingNames += (missingNames.empty() ? "" : ", ") + std::string(name);
    }
}

/*! Resolves all the functions of e384_cyusb.h. Returns false if any is missing. */
bool resolveAll(HMODULE module, CyUsbFunctions &table, std::string &error) {
    std::string missingNames;
    resolve(module, "cyw_api_version", table.apiVersion, missingNames);
    resolve(module, "cyw_status_string", table.statusString, missingNames);
    resolve(module, "cyw_device_count", table.deviceCount, missingNames);
    resolve(module, "cyw_device_info", table.deviceInfo, missingNames);
    resolve(module, "cyw_fx3_load_fw_if_bootloader", table.fx3LoadFwIfBootloader, missingNames);
    resolve(module, "cyw_open", table.open, missingNames);
    resolve(module, "cyw_close", table.close, missingNames);
    resolve(module, "cyw_bulk_config", table.bulkConfig, missingNames);
    resolve(module, "cyw_bulk_read", table.bulkRead, missingNames);
    resolve(module, "cyw_bulk_write", table.bulkWrite, missingNames);
    resolve(module, "cyw_bulk_abort", table.bulkAbort, missingNames);
    resolve(module, "cyw_bulk_reset", table.bulkReset, missingNames);
    resolve(module, "cyw_vendor_request", table.vendorRequest, missingNames);
    resolve(module, "cyw_last_status", table.lastStatus, missingNames);
    resolve(module, "cyw_last_error_message", table.lastErrorMessage, missingNames);

    if (!missingNames.empty()) {
        error = "e384_cyusb.dll does not export: " + missingNames;
        return false;
    }
    return true;
}

#endif // _WIN32

} // namespace

/* ------------------------------------------------------------------------- */
/*  Presence and loading                                                     */
/* ------------------------------------------------------------------------- */

#ifdef _WIN32

bool CyUsbWrapper::isDevicePresent() {
    return LibraryLoader::isUsbDevicePresent({ElementsVidPattern, Fx3BootloaderPattern});
}

bool CyUsbWrapper::load() {
    if (loadedFlag.load(std::memory_order_acquire)) {
        return true;
    }

    std::lock_guard <std::mutex> lock(loadMutex);
    if (loadedFlag.load(std::memory_order_acquire)) {
        return true; /*!< Loaded by another thread while waiting for the lock */
    }

    std::string error;
    HMODULE module = openDll(error);
    if (module == nullptr) {
        lastLoadError = error;
        return false;
    }

    CyUsbFunctions table;
    if (!resolveAll(module, table, error)) {
        FreeLibrary(module);
        lastLoadError = error;
        return false;
    }

    /*! The header copied in e384commLib and the DLL must describe the same interface */
    int dllVersion = table.apiVersion();
    if (dllVersion != CYW_API_VERSION) {
        FreeLibrary(module);
        lastLoadError = "e384_cyusb.dll has API version " + std::to_string(dllVersion)
                + ", e384commLib needs version " + std::to_string(CYW_API_VERSION);
        return false;
    }

    /*! Publish the table before the flag (release): a thread that sees the flag sees the table */
    functions = table;
    lastLoadError.clear();
    loadedFlag.store(true, std::memory_order_release);
    return true;
}

#else // not Windows: CyAPI and the CyUSB3 driver exist only on Windows

bool CyUsbWrapper::isDevicePresent() {
    return false;
}

bool CyUsbWrapper::load() {
    std::lock_guard <std::mutex> lock(loadMutex);
    lastLoadError = "UDB devices are supported only on Windows";
    return false;
}

#endif

bool CyUsbWrapper::isLoaded() {
    return loadedFlag.load(std::memory_order_acquire);
}

std::string CyUsbWrapper::getLastLoadError() {
    std::lock_guard <std::mutex> lock(loadMutex);
    return lastLoadError;
}

std::string CyUsbWrapper::getLastErrorMessage() {
    if (!isLoaded()) {
        return getLastLoadError();
    }
    char buffer[512];
    if (functions.lastErrorMessage(buffer, static_cast <int> (sizeof(buffer))) != CYW_OK) {
        return "";
    }
    return buffer;
}

/* ------------------------------------------------------------------------- */
/*  Forwarding methods                                                       */
/* ------------------------------------------------------------------------- */

int CyUsbWrapper::deviceCount(int *count) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.deviceCount(count);
}

int CyUsbWrapper::deviceInfo(int index, unsigned short *vid, unsigned short *pid, char *serial, int serialLen) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.deviceInfo(index, vid, pid, serial, serialLen);
}

int CyUsbWrapper::fx3LoadFwIfBootloader(int index, const char *fwPath, int *loaded, int *fx3Error) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.fx3LoadFwIfBootloader(index, fwPath, loaded, fx3Error);
}

int CyUsbWrapper::open(int index, cyw_device **dev) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.open(index, dev);
}

void CyUsbWrapper::close(cyw_device *dev) {
    if (!isLoaded()) {
        return;
    }
    functions.close(dev);
}

int CyUsbWrapper::bulkConfig(cyw_device *dev, unsigned long inXferSize, unsigned long *actualInXferSize,
                             unsigned long inTimeoutMs, unsigned long outTimeoutMs) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.bulkConfig(dev, inXferSize, actualInXferSize, inTimeoutMs, outTimeoutMs);
}

int CyUsbWrapper::bulkRead(cyw_device *dev, unsigned char *buf, long *len, int packetMode) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.bulkRead(dev, buf, len, packetMode);
}

int CyUsbWrapper::bulkWrite(cyw_device *dev, const unsigned char *buf, long *len) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.bulkWrite(dev, buf, len);
}

int CyUsbWrapper::bulkAbort(cyw_device *dev, int direction) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.bulkAbort(dev, direction);
}

int CyUsbWrapper::bulkReset(cyw_device *dev) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.bulkReset(dev);
}

int CyUsbWrapper::vendorRequest(cyw_device *dev, int direction, unsigned char request,
                                unsigned short value, unsigned short index, unsigned char *buf, long *len) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.vendorRequest(dev, direction, request, value, index, buf, len);
}

int CyUsbWrapper::lastStatus(cyw_device *dev, unsigned long *ntStatus, unsigned long *usbdStatus) {
    if (!isLoaded()) {
        return CYW_ERR_NOT_LOADED;
    }
    return functions.lastStatus(dev, ntStatus, usbdStatus);
}
