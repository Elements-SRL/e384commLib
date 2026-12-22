#include "okfrontpanelwrapper.h"

#include <atomic>
#include <mutex>

#ifdef _MSC_VER
#include <windows.h>
#include <delayimp.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <vector>

#include "libraryloader.h"
#endif // _MSC_VER

/*! Only for the version constants (OK_API_VERSION_*) and the version functions */
#include "okFrontPanel.h"

namespace {

/*! true once the DLL is loaded and checked. Never goes back to false: the DLL is not unloaded. */
std::atomic <bool> loadedFlag(false);

/*! Serializes load() and protects lastLoadError */
std::mutex loadMutex;
std::string lastLoadError;

#ifdef _MSC_VER

/*! Opal Kelly USB vendor ID, as it appears in the USB instance ids (e.g. "USB\VID_151F&PID_xxxx\serial").
 *  If the Elements boards use a custom VID, add it here. */
constexpr const wchar_t * OpalKellyVidPattern = L"VID_151F";

/*! Must be the same name the import library okFrontPanel.lib uses and /DELAYLOAD names in CMakeLists.txt */
constexpr const wchar_t * DllName = L"okFrontPanel.dll";
constexpr const char * DllNameAnsi = "okFrontPanel.dll";

/*! Folder where the FrontPanel driver are installed (FrontPanelUSB-DriverOnly) */
constexpr const wchar_t * OpalKellyApiSubfolder = L"Opal Kelly\\FrontPanelUSB\\API\\lib\\x64";

/*! Code as 8 hex digits, e.g. "C06D007F" */
std::string hexText(unsigned long code) {
    char text[16];
    sprintf_s(text, "%08lX", code);
    return std::string(text);
}

/*! Folder where the FrontPanel driver installer puts okFrontPanel.dll, e.g.
 *  "C:\Program Files\Opal Kelly\FrontPanelUSB\API\lib\x64". Empty if it cannot be found. */
std::filesystem::path opalKellyApiFolder() {
    const std::filesystem::path programFiles = LibraryLoader::programFilesFolder();
    if (programFiles.empty()) {
        return {};
    }
    return programFiles / OpalKellyApiSubfolder;
}

/*! Loads okFrontPanel.dll from the first of these folders that contains it:
 *  1. the folder of the module of e384commLib, then the Elements libraries folder (LibraryLoader::defaultFolders);
 *  2. the folder of the FrontPanel driver installer (opalKellyApiFolder);
 *  then from System32 (see LibraryLoader::loadFromFolders).
 *  On failure returns nullptr and writes the reason in error. */
HMODULE openDll(std::string &error) {
    std::vector <std::filesystem::path> folders = LibraryLoader::defaultFolders();
    folders.push_back(opalKellyApiFolder());
    return LibraryLoader::loadFromFolders(DllName, folders, error);
}

/*! Details of a delay-load failure, filled by the exception filter */
struct DelayLoadFailure {
    DWORD exceptionCode = 0;
    char functionName[128] = {0}; /*!< Name of the missing function, empty if unknown */
};

/*! Exception filter for resolveAllImports: handles only the two exceptions raised by the
 *  delay-load helper (DLL not found, function not found), as ok_DelayLoadDllExceptionFilter
 *  in okFrontPanel.h does. Any other exception goes on as usual. */
int delayLoadFilter(EXCEPTION_POINTERS *exceptionPointers, DelayLoadFailure &failure) {
    const DWORD code = exceptionPointers->ExceptionRecord->ExceptionCode;
    if (code != VcppException(ERROR_SEVERITY_ERROR, ERROR_MOD_NOT_FOUND) &&
            code != VcppException(ERROR_SEVERITY_ERROR, ERROR_PROC_NOT_FOUND)) {
        return EXCEPTION_CONTINUE_SEARCH;
    }

    failure.exceptionCode = code;

    /*! The delay-load helper passes a DelayLoadInfo as first parameter of the exception */
    if (exceptionPointers->ExceptionRecord->NumberParameters >= 1) {
        const DelayLoadInfo *info = reinterpret_cast <const DelayLoadInfo *> (exceptionPointers->ExceptionRecord->ExceptionInformation[0]);
        if (info != nullptr && info->dlp.fImportByName && info->dlp.szProcName != nullptr) {
            strncpy_s(failure.functionName, sizeof(failure.functionName), info->dlp.szProcName, _TRUNCATE);
        }
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

/*! Binds now all the delay-loaded imports of okFrontPanel.dll, instead of one by one at the first call.
 *  Returns the HRESULT of __HrLoadAllImportsForDll, or E_FAIL if the helper raised an exception.
 *  No C++ objects with destructors in this function: MSVC does not allow __try/__except together
 *  with C++ object unwinding in the same function. */
HRESULT resolveAllImports(DelayLoadFailure &failure) {
    __try {
        return __HrLoadAllImportsForDll(DllNameAnsi);
    }
    __except (delayLoadFilter(GetExceptionInformation(), failure)) {
        return E_FAIL;
    }
}

#endif // _MSC_VER

} // namespace

/* ------------------------------------------------------------------------- */
/*  Presence and loading                                                     */
/* ------------------------------------------------------------------------- */

#ifdef _MSC_VER

bool OkFrontPanelWrapper::isDevicePresent() {
    return LibraryLoader::isUsbDevicePresent({OpalKellyVidPattern});
}

bool OkFrontPanelWrapper::load() {
    if (loadedFlag.load(std::memory_order_acquire)) {
        return true;
    }

    std::lock_guard <std::mutex> lock(loadMutex);
    if (loadedFlag.load(std::memory_order_acquire)) {
        return true; /*!< Loaded by another thread while waiting for the lock */
    }

    /*! 1. Load the DLL from the allowed folders. The delay-load helper loads the DLL by name
     *  (LoadLibraryExA("okFrontPanel.dll")): since a module with that name is already loaded,
     *  Windows returns this one and never searches the PATH. */
    std::string error;
    HMODULE module = openDll(error);
    if (module == nullptr) {
        lastLoadError = error;
        return false;
    }

    /*! From here on the module is never freed, even on failure: some imports may already point into it */

    /*! 2. Bind all the imports now: a missing function is reported here */
    DelayLoadFailure failure;
    HRESULT result = resolveAllImports(failure);
    if (failure.exceptionCode == VcppException(ERROR_SEVERITY_ERROR, ERROR_PROC_NOT_FOUND)) {
        lastLoadError = "okFrontPanel.dll does not export "
                + (failure.functionName[0] != '\0' ? std::string(failure.functionName) : std::string("a function used by e384commLib"))
                + " (the DLL is probably too old)";
        return false;
    }
    if (failure.exceptionCode != 0) {
        lastLoadError = "okFrontPanel.dll cannot be loaded (delay-load exception 0x" + hexText(failure.exceptionCode) + ")";
        return false;
    }
    /*! HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND): okFrontPanel.dll is not in the delay-load table of
     *  this module, i.e. it is imported normally (/DELAYLOAD missing in the link options). Then it was
     *  already loaded when the program started and the functions are already bound: nothing to do. */
    if (FAILED(result) && result != HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND)) {
        lastLoadError = "okFrontPanel.dll cannot be loaded (__HrLoadAllImportsForDll returned 0x"
                + hexText(static_cast <unsigned long> (result)) + ")";
        return false;
    }

    /*! 3. The DLL must be at least as recent as the okFrontPanel.h used to build e384commLib */
    if (!okFrontPanel_CheckAPIVersion(OK_API_VERSION_MAJOR, OK_API_VERSION_MINOR, OK_API_VERSION_MICRO)) {
        const char *dllVersion = okFrontPanel_GetAPIVersionString();
        lastLoadError = "okFrontPanel.dll has version " + std::string(dllVersion != nullptr ? dllVersion : "unknown")
                + ", e384commLib needs version " + OK_API_VERSION_STRING + " or newer";
        return false;
    }

    lastLoadError.clear();
    loadedFlag.store(true, std::memory_order_release);
    return true;
}

#else // not MSVC: no delay-loading, okFrontPanel is loaded with the program

bool OkFrontPanelWrapper::isDevicePresent() {
    return true;
}

bool OkFrontPanelWrapper::load() {
    loadedFlag.store(true, std::memory_order_release);
    return true;
}

#endif

bool OkFrontPanelWrapper::isLoaded() {
    return loadedFlag.load(std::memory_order_acquire);
}

std::string OkFrontPanelWrapper::getLastLoadError() {
    std::lock_guard <std::mutex> lock(loadMutex);
    return lastLoadError;
}
