#ifndef LIBRARYLOADER_H
#define LIBRARYLOADER_H

/*! \file libraryloader.h
 *  \brief Helpers shared by the wrappers of the vendor libraries loaded at runtime
 *  (okfrontpanelwrapper.cpp, cyusbwrapper.cpp): where to search a DLL, how to load it, and whether
 *  a USB device is plugged in before loading anything. Windows only.
 *  The FTDI libraries are loaded by ftdi_utils, which has its own equivalent code. */

#ifdef _WIN32

#include <windows.h>

#include <filesystem>
#include <string>
#include <vector>

namespace LibraryLoader {

/*! Path as UTF-8 text, for the error messages */
std::string pathToText(const std::filesystem::path &path);

/*! Text of a Windows error code, e.g. "error 126 (The specified module could not be found.)" */
std::string windowsErrorText(DWORD errorCode);

/*! Folder of the module that contains e384commLib: the executable when e384commLib is linked
 *  statically (EMCR), e384commlib_labview.dll for the LabVIEW wrapper.
 *  Empty if it cannot be found. */
std::filesystem::path folderOfThisModule();

/*! Program Files folder (64-bit), asked to Windows: it may be on another drive. It is the folder
 *  that Inno Setup calls {commonpf64}. Empty if it cannot be found. */
std::filesystem::path programFilesFolder();

/*! Folder where the Elements driver installer puts the vendor libraries that have no folder of their
 *  own, e.g. "C:\Program Files\Elements\Libraries". Must match the folder used by
 *  the installer and by ftdi_utils (elementsLibrariesFolder in ftdilibraries.cpp).
 *  Empty if the Program Files folder cannot be found. */
std::filesystem::path elementsLibrariesFolder();

/*! Folders searched for every vendor library, in this order:
 *  1. folderOfThisModule(): a copy shipped with the program always wins;
 *  2. elementsLibrariesFolder(). */
std::vector <std::filesystem::path> defaultFolders();

/*! Loads dllName from the first of folders that contains it, otherwise from System32.
 *  Empty folders are skipped. A file that is found but cannot be loaded (wrong architecture,
 *  missing dependency) is an error: the next folders are not tried, so that a broken copy is not
 *  hidden. The dependencies of the DLL (MSVC runtime) are searched in its folder, then in System32.
 *  The current directory and the PATH are never searched.
 *  On failure returns nullptr and writes the reason in error, listing the folders searched. */
HMODULE loadFromFolders(const wchar_t *dllName, const std::vector <std::filesystem::path> &folders, std::string &error);

/*! true if a USB device whose instance id contains one of the patterns (e.g. L"VID_151F" or
 *  L"VID_04B4&PID_00F3", upper case) is plugged in. Does not load any vendor library.
 *  Also true when Windows cannot tell: better to try loading the DLL than to hide a device. */
bool isUsbDevicePresent(const std::vector <const wchar_t *> &patterns);

} // namespace LibraryLoader

#endif // _WIN32

#endif // LIBRARYLOADER_H
