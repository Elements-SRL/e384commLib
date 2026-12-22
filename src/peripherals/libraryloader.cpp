#include "libraryloader.h"

#ifdef _WIN32

#include <cfgmgr32.h> /*! After windows.h (included by libraryloader.h) */
#include <shlobj.h>   /*! SHGetKnownFolderPath, FOLDERID_ProgramFiles */

#include <cwctype>
#include <system_error>

#ifdef _MSC_VER
#pragma comment(lib, "cfgmgr32.lib") /*! CM_Get_Device_ID_List */
#pragma comment(lib, "shell32.lib")  /*! SHGetKnownFolderPath */
#pragma comment(lib, "ole32.lib")    /*! CoTaskMemFree */
#pragma comment(lib, "uuid.lib")     /*! FOLDERID_ProgramFiles */
#endif

/*! Defined in cfgmgr32.h only for recent Windows SDK targets: same value as the SDK */
#ifndef CM_GETIDLIST_FILTER_PRESENT
#define CM_GETIDLIST_FILTER_PRESENT (0x00000100)
#endif

namespace {

/*! Any object of this module: its address tells GetModuleHandleExW which module contains e384commLib */
const int moduleMarker = 0;

/*! Relative to the Program Files folder. */
constexpr const wchar_t * ElementsLibrariesSubfolder = L"Elements\\Libraries";

/*! Asks Windows for the instance ids of the USB devices currently plugged in.
 *  The answer is a single buffer with all the ids one after the other, each terminated by '\0',
 *  and an extra '\0' at the end, e.g. "USB\VID_3523&PID_00F0\123\0USB\VID_046D...\0\0".
 *  (Same code as usbdevicepresence.cpp in ftdi_utils.) */
bool readPresentUsbDeviceIds(std::vector <wchar_t> &idBuffer) {
    const ULONG filter = CM_GETIDLIST_FILTER_ENUMERATOR | CM_GETIDLIST_FILTER_PRESENT;
    const int maxAttempts = 5;

    for (int attempt = 0; attempt < maxAttempts; attempt++) {
        /*! First ask how big the buffer must be, then fill it */
        ULONG length = 0;
        if (CM_Get_Device_ID_List_SizeW(&length, L"USB", filter) != CR_SUCCESS) {
            return false;
        }

        idBuffer.assign(length, L'\0');
        CONFIGRET result = CM_Get_Device_ID_ListW(L"USB", idBuffer.data(), length, filter);
        if (result == CR_SUCCESS) {
            return true;
        }

        /*! CR_BUFFER_SMALL: a device was plugged in between the two calls, try again */
        if (result != CR_BUFFER_SMALL) {
            return false;
        }
    }
    return false;
}

/*! true if the instance id contains the pattern, ignoring the case */
bool idContains(std::wstring id, const wchar_t *pattern) {
    for (wchar_t &character : id) {
        character = towupper(character);
    }
    return id.find(pattern) != std::wstring::npos;
}

} // namespace

namespace LibraryLoader {

std::string pathToText(const std::filesystem::path &path) {
    const std::u8string utf8 = path.u8string();
    return std::string(utf8.begin(), utf8.end());
}

std::string windowsErrorText(DWORD errorCode) {
    return "error " + std::to_string(errorCode) + " ("
            + std::system_category().message(static_cast <int> (errorCode)) + ")";
}

std::filesystem::path folderOfThisModule() {
    HMODULE module = nullptr;
    const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    if (!GetModuleHandleExW(flags, reinterpret_cast <LPCWSTR> (&moduleMarker), &module)) {
        return {};
    }

    /*! GetModuleFileNameW truncates silently: grow the buffer until the whole path fits */
    std::vector <wchar_t> buffer(MAX_PATH);
    while (true) {
        DWORD length = GetModuleFileNameW(module, buffer.data(), static_cast <DWORD> (buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size()) {
            return std::filesystem::path(std::wstring(buffer.data(), length)).parent_path();
        }
        buffer.resize(buffer.size()*2);
    }
}

std::filesystem::path programFilesFolder() {
    PWSTR programFiles = nullptr;
    const HRESULT result = SHGetKnownFolderPath(FOLDERID_ProgramFiles, 0, nullptr, &programFiles);
    std::filesystem::path folder;
    if (SUCCEEDED(result) && programFiles != nullptr) {
        folder = std::filesystem::path(programFiles);
    }
    CoTaskMemFree(programFiles); /*!< Required also on failure; accepts nullptr */
    return folder;
}

std::filesystem::path elementsLibrariesFolder() {
    const std::filesystem::path programFiles = programFilesFolder();
    if (programFiles.empty()) {
        return {};
    }
    return programFiles / ElementsLibrariesSubfolder;
}

std::vector <std::filesystem::path> defaultFolders() {
    return {folderOfThisModule(), elementsLibrariesFolder()};
}

HMODULE loadFromFolders(const wchar_t *dllName, const std::vector <std::filesystem::path> &folders, std::string &error) {
    std::string searched; /*!< Folders checked, for the error message */

    for (const std::filesystem::path &folder : folders) {
        if (folder.empty()) {
            continue;
        }
        searched += (searched.empty() ? "" : ", ") + pathToText(folder);

        const std::filesystem::path fullPath = folder / dllName;
        std::error_code existsError;
        if (std::filesystem::exists(fullPath, existsError)) {
            /*! LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR: the dependencies of the DLL (MSVC runtime) are
             *  searched in its folder too, then in System32. Never in the PATH. */
            HMODULE module = LoadLibraryExW(fullPath.c_str(), nullptr,
                                            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
            if (module == nullptr) {
                /*! The file is there but cannot be loaded (wrong architecture, missing dependency...) */
                error = "cannot load " + pathToText(fullPath) + ": " + windowsErrorText(GetLastError());
            }
            return module;
        }
    }

    HMODULE module = LoadLibraryExW(dllName, nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (module == nullptr) {
        const DWORD errorCode = GetLastError();
        error = pathToText(std::filesystem::path(dllName)) + " not found in "
                + (searched.empty() ? std::string("the application folder") : searched)
                + " nor in System32 (" + windowsErrorText(errorCode) + ")";
    }
    return module;
}

bool isUsbDevicePresent(const std::vector <const wchar_t *> &patterns) {
    std::vector <wchar_t> idBuffer;
    if (!readPresentUsbDeviceIds(idBuffer)) {
        /*! Unknown: better to try loading the DLL than to hide a device */
        return true;
    }

    /*! Walk the '\0' separated ids */
    size_t position = 0;
    while (position < idBuffer.size() && idBuffer[position] != L'\0') {
        std::wstring id(&idBuffer[position]); /*!< Copies up to the next '\0' */
        position += id.size()+1;

        for (const wchar_t *pattern : patterns) {
            if (idContains(id, pattern)) {
                return true;
            }
        }
    }
    return false;
}

} // namespace LibraryLoader

#endif // _WIN32
