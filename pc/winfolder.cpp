// Windows: folder chooser for the ROM folder (the counterpart of macicon.mm's NSOpenPanel). Kept in its own file because windows.h
// defines macros (min, max, ERROR...) that would clash with the rest of the front-end.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>

extern "C" int mk2_choose_folder(char *out, int n)
{
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    BROWSEINFOW bi = {};
    bi.lpszTitle = L"Choose the folder with the unzipped mk2.zip files (the ROMs)";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    int ok = 0;
    if (pidl) {
        wchar_t w[MAX_PATH * 2];
        if (SHGetPathFromIDListW(pidl, w) && WideCharToMultiByte(CP_UTF8, 0, w, -1, out, n, nullptr, nullptr) > 0) ok = 1;
        CoTaskMemFree(pidl);
    }
    if (SUCCEEDED(hr)) CoUninitialize();
    return ok;
}
