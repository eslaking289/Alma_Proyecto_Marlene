#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define CINTERFACE
#define COBJMACROS

#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wchar.h>
#include "EventToken.h"
#include "WebView2.h"
#include "resource.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

#define APP_MAX_URL_LENGTH 2084

typedef HRESULT (STDAPICALLTYPE *PFN_CreateCoreWebView2EnvironmentWithOptions)(
    PCWSTR browserExecutableFolder,
    PCWSTR userDataFolder,
    ICoreWebView2EnvironmentOptions *environmentOptions,
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *environmentCreatedHandler);

typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(
    HWND hwnd,
    DWORD dwAttribute,
    LPCVOID pvAttribute,
    DWORD cbAttribute);

static HINSTANCE g_hInst = NULL;
static HWND g_hwnd = NULL;
static HMODULE g_hWebView2Loader = NULL;
static ICoreWebView2Environment *g_env = NULL;
static ICoreWebView2Controller *g_controller = NULL;
static ICoreWebView2 *g_webview = NULL;
static BOOL g_fallbackLaunched = FALSE;

static WCHAR g_appDir[MAX_PATH] = {0};
static WCHAR g_htmlPath[MAX_PATH] = {0};
static WCHAR g_dllPath[MAX_PATH] = {0};
static WCHAR g_userDataDir[MAX_PATH] = {0};

static void ResizeWebView(void) {
    if (!g_controller || !g_hwnd) return;
    RECT bounds;
    if (GetClientRect(g_hwnd, &bounds)) {
        ICoreWebView2Controller_put_Bounds(g_controller, bounds);
    }
}

static BOOL FileExistsWithSize(LPCWSTR path, DWORD expectedSize) {
    WIN32_FILE_ATTRIBUTE_DATA fad;
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &fad)) {
        return FALSE;
    }
    if (fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        return FALSE;
    }
    return (fad.nFileSizeHigh == 0 && fad.nFileSizeLow == expectedSize);
}

static BOOL ExtractResourceToFile(UINT resId, LPCWSTR targetPath) {
    HRSRC hRes = FindResourceW(g_hInst, MAKEINTRESOURCEW(resId), RT_RCDATA);
    if (!hRes) return FALSE;

    DWORD resSize = SizeofResource(g_hInst, hRes);
    if (resSize == 0) return FALSE;

    if (FileExistsWithSize(targetPath, resSize)) {
        return TRUE;
    }

    HGLOBAL hData = LoadResource(g_hInst, hRes);
    if (!hData) return FALSE;

    const BYTE *pBytes = (const BYTE *)LockResource(hData);
    if (!pBytes) return FALSE;

    HANDLE hFile = CreateFileW(
        targetPath,
        GENERIC_WRITE,
        FILE_SHARE_READ,
        NULL,
        CREATE_ALWAYS,
        FILE_ATTRIBUTE_NORMAL,
        NULL);

    if (hFile == INVALID_HANDLE_VALUE) {
        /* If already in use by another instance, check if file exists on disk */
        DWORD err = GetLastError();
        if (err == ERROR_SHARING_VIOLATION && GetFileAttributesW(targetPath) != INVALID_FILE_ATTRIBUTES) {
            return TRUE;
        }
        return FALSE;
    }

    DWORD written = 0;
    BOOL ok = WriteFile(hFile, pBytes, resSize, &written, NULL) && (written == resSize);
    CloseHandle(hFile);
    return ok;
}

static BOOL BuildFileUrl(LPCWSTR filePath, WCHAR *urlOut, DWORD urlCap) {
    DWORD len = urlCap;
    HRESULT hr = UrlCreateFromPathW(filePath, urlOut, &len, 0);
    return SUCCEEDED(hr);
}

static BOOL TryFindBrowserInReg(LPCWSTR subKey, WCHAR *outPath, DWORD outChars) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        if (RegOpenKeyExW(HKEY_CURRENT_USER, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
            return FALSE;
        }
    }
    DWORD sizeBytes = outChars * sizeof(WCHAR);
    DWORD type = 0;
    LONG rc = RegQueryValueExW(hKey, NULL, NULL, &type, (LPBYTE)outPath, &sizeBytes);
    RegCloseKey(hKey);
    if (rc == ERROR_SUCCESS && (type == REG_SZ || type == REG_EXPAND_SZ)) {
        WCHAR expanded[MAX_PATH];
        if (ExpandEnvironmentStringsW(outPath, expanded, MAX_PATH) > 0) {
            wcsncpy(outPath, expanded, outChars - 1);
            outPath[outChars - 1] = L'\0';
        }
        DWORD attr = GetFileAttributesW(outPath);
        if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
            return TRUE;
        }
    }
    return FALSE;
}

static BOOL FindDedicatedBrowser(WCHAR *outPath, DWORD outChars) {
    static const LPCWSTR envCandidates[] = {
        L"%ProgramFiles(x86)%\\Microsoft\\Edge\\Application\\msedge.exe",
        L"%ProgramFiles%\\Microsoft\\Edge\\Application\\msedge.exe",
        L"%LocalAppData%\\Microsoft\\Edge\\Application\\msedge.exe",
        L"%ProgramFiles%\\Google\\Chrome\\Application\\chrome.exe",
        L"%ProgramFiles(x86)%\\Google\\Chrome\\Application\\chrome.exe",
        L"%LocalAppData%\\Google\\Chrome\\Application\\chrome.exe"
    };

    for (size_t i = 0; i < sizeof(envCandidates) / sizeof(envCandidates[0]); i++) {
        WCHAR expanded[MAX_PATH];
        DWORD n = ExpandEnvironmentStringsW(envCandidates[i], expanded, MAX_PATH);
        if (n > 0 && n < MAX_PATH) {
            DWORD attr = GetFileAttributesW(expanded);
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) {
                wcsncpy(outPath, expanded, outChars - 1);
                outPath[outChars - 1] = L'\0';
                return TRUE;
            }
        }
    }

    if (TryFindBrowserInReg(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\msedge.exe", outPath, outChars)) {
        return TRUE;
    }
    if (TryFindBrowserInReg(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\chrome.exe", outPath, outChars)) {
        return TRUE;
    }
    return FALSE;
}

static void LaunchBrowserFallback(void) {
    if (g_fallbackLaunched) return;
    g_fallbackLaunched = TRUE;

    WCHAR fileUrl[APP_MAX_URL_LENGTH];
    if (!BuildFileUrl(g_htmlPath, fileUrl, APP_MAX_URL_LENGTH)) {
        ShellExecuteW(NULL, L"open", g_htmlPath, NULL, NULL, SW_SHOWNORMAL);
        PostQuitMessage(0);
        return;
    }

    WCHAR browserExe[MAX_PATH];
    if (FindDedicatedBrowser(browserExe, MAX_PATH)) {
        WCHAR profileDir[MAX_PATH];
        _snwprintf(profileDir, MAX_PATH, L"%s\\BrowserFallback", g_appDir);
        profileDir[MAX_PATH - 1] = L'\0';
        CreateDirectoryW(profileDir, NULL);

        WCHAR cmdLine[2048];
        _snwprintf(
            cmdLine,
            sizeof(cmdLine) / sizeof(cmdLine[0]),
            L"\"%s\" --app=\"%s\" --user-data-dir=\"%s\" --no-first-run --disable-features=msEdgeSidebarV2",
            browserExe,
            fileUrl,
            profileDir);
        cmdLine[(sizeof(cmdLine) / sizeof(cmdLine[0])) - 1] = L'\0';

        STARTUPINFOW si;
        PROCESS_INFORMATION pi;
        ZeroMemory(&si, sizeof(si));
        ZeroMemory(&pi, sizeof(pi));
        si.cb = sizeof(si);

        if (CreateProcessW(browserExe, cmdLine, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            if (g_hwnd) DestroyWindow(g_hwnd);
            PostQuitMessage(0);
            return;
        }
    }

    ShellExecuteW(NULL, L"open", g_htmlPath, NULL, NULL, SW_SHOWNORMAL);
    if (g_hwnd) DestroyWindow(g_hwnd);
    PostQuitMessage(0);
}

static void EnableDarkTitleBar(HWND hwnd) {
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (!hDwm) return;

    PFN_DwmSetWindowAttribute pfnDwmSetWindowAttribute =
        (PFN_DwmSetWindowAttribute)(void *)GetProcAddress(hDwm, "DwmSetWindowAttribute");
    if (pfnDwmSetWindowAttribute) {
        BOOL dark = TRUE;
        if (FAILED(pfnDwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark)))) {
            /* Windows 10 pre-20H1 attribute ID */
            pfnDwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
        }
    }
    FreeLibrary(hDwm);
}

/* ---- Pure C COM Handlers for WebView2 ---- */

typedef struct EnvHandler {
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler iface;
    LONG refCount;
} EnvHandler;

typedef struct CtrlHandler {
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler iface;
    LONG refCount;
} CtrlHandler;

static HRESULT STDMETHODCALLTYPE CtrlHandler_QueryInterface(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This,
    REFIID riid,
    void **ppvObject)
{
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)) {
        *ppvObject = This;
        ICoreWebView2CreateCoreWebView2ControllerCompletedHandler_AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE CtrlHandler_AddRef(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This)
{
    CtrlHandler *self = (CtrlHandler *)This;
    return (ULONG)InterlockedIncrement(&self->refCount);
}

static ULONG STDMETHODCALLTYPE CtrlHandler_Release(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This)
{
    CtrlHandler *self = (CtrlHandler *)This;
    LONG count = InterlockedDecrement(&self->refCount);
    return (ULONG)count;
}

static HRESULT STDMETHODCALLTYPE CtrlHandler_Invoke(
    ICoreWebView2CreateCoreWebView2ControllerCompletedHandler *This,
    HRESULT errorCode,
    ICoreWebView2Controller *controller)
{
    (void)This;
    if (FAILED(errorCode) || !controller) {
        LaunchBrowserFallback();
        return S_OK;
    }

    g_controller = controller;
    ICoreWebView2Controller_AddRef(g_controller);

    if (FAILED(ICoreWebView2Controller_get_CoreWebView2(g_controller, &g_webview)) || !g_webview) {
        LaunchBrowserFallback();
        return S_OK;
    }

    ICoreWebView2Settings *settings = NULL;
    if (SUCCEEDED(ICoreWebView2_get_Settings(g_webview, &settings)) && settings) {
        ICoreWebView2Settings_put_IsStatusBarEnabled(settings, FALSE);
        ICoreWebView2Settings_Release(settings);
    }

    ResizeWebView();
    ICoreWebView2Controller_put_IsVisible(g_controller, TRUE);

    WCHAR fileUrl[APP_MAX_URL_LENGTH];
    if (BuildFileUrl(g_htmlPath, fileUrl, APP_MAX_URL_LENGTH)) {
        ICoreWebView2_Navigate(g_webview, fileUrl);
    } else {
        LaunchBrowserFallback();
    }
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2ControllerCompletedHandlerVtbl g_ctrlVtbl = {
    CtrlHandler_QueryInterface,
    CtrlHandler_AddRef,
    CtrlHandler_Release,
    CtrlHandler_Invoke
};

static CtrlHandler g_ctrlHandler = { { &g_ctrlVtbl }, 1 };

static HRESULT STDMETHODCALLTYPE EnvHandler_QueryInterface(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This,
    REFIID riid,
    void **ppvObject)
{
    if (!ppvObject) return E_POINTER;
    if (IsEqualIID(riid, &IID_IUnknown) ||
        IsEqualIID(riid, &IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)) {
        *ppvObject = This;
        ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler_AddRef(This);
        return S_OK;
    }
    *ppvObject = NULL;
    return E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE EnvHandler_AddRef(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This)
{
    EnvHandler *self = (EnvHandler *)This;
    return (ULONG)InterlockedIncrement(&self->refCount);
}

static ULONG STDMETHODCALLTYPE EnvHandler_Release(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This)
{
    EnvHandler *self = (EnvHandler *)This;
    LONG count = InterlockedDecrement(&self->refCount);
    return (ULONG)count;
}

static HRESULT STDMETHODCALLTYPE EnvHandler_Invoke(
    ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler *This,
    HRESULT errorCode,
    ICoreWebView2Environment *env)
{
    (void)This;
    if (FAILED(errorCode) || !env) {
        LaunchBrowserFallback();
        return S_OK;
    }

    g_env = env;
    ICoreWebView2Environment_AddRef(g_env);

    HRESULT hr = ICoreWebView2Environment_CreateCoreWebView2Controller(
        g_env,
        g_hwnd,
        &g_ctrlHandler.iface);

    if (FAILED(hr)) {
        LaunchBrowserFallback();
    }
    return S_OK;
}

static ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandlerVtbl g_envVtbl = {
    EnvHandler_QueryInterface,
    EnvHandler_AddRef,
    EnvHandler_Release,
    EnvHandler_Invoke
};

static EnvHandler g_envHandler = { { &g_envVtbl }, 1 };

static BOOL InitializeWebView2(void) {
    g_hWebView2Loader = LoadLibraryW(g_dllPath);
    if (!g_hWebView2Loader) {
        return FALSE;
    }

    PFN_CreateCoreWebView2EnvironmentWithOptions pfnCreateEnv =
        (PFN_CreateCoreWebView2EnvironmentWithOptions)(void *)GetProcAddress(
            g_hWebView2Loader,
            "CreateCoreWebView2EnvironmentWithOptions");

    if (!pfnCreateEnv) {
        return FALSE;
    }

    HRESULT hr = pfnCreateEnv(NULL, g_userDataDir, NULL, &g_envHandler.iface);
    return SUCCEEDED(hr);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            ResizeWebView();
            return 0;

        case WM_DPICHANGED: {
            const RECT *prcNew = (const RECT *)lParam;
            if (prcNew) {
                SetWindowPos(
                    hwnd,
                    NULL,
                    prcNew->left,
                    prcNew->top,
                    prcNew->right - prcNew->left,
                    prcNew->bottom - prcNew->top,
                    SWP_NOZORDER | SWP_NOACTIVATE);
            }
            ResizeWebView();
            return 0;
        }

        case WM_DESTROY:
            if (g_webview) {
                ICoreWebView2_Release(g_webview);
                g_webview = NULL;
            }
            if (g_controller) {
                ICoreWebView2Controller_Close(g_controller);
                ICoreWebView2Controller_Release(g_controller);
                g_controller = NULL;
            }
            if (g_env) {
                ICoreWebView2Environment_Release(g_env);
                g_env = NULL;
            }
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

static BOOL PrepareLocalAppDataPaths(void) {
    WCHAR localAppData[MAX_PATH] = {0};
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, SHGFP_TYPE_CURRENT, localAppData))) {
        DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", localAppData, MAX_PATH);
        if (n == 0 || n >= MAX_PATH) {
            GetTempPathW(MAX_PATH, localAppData);
        }
    }

    _snwprintf(g_appDir, MAX_PATH, L"%s\\Biorreactor", localAppData);
    g_appDir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(g_appDir, NULL);

    _snwprintf(g_htmlPath, MAX_PATH, L"%s\\Biorreactor.html", g_appDir);
    g_htmlPath[MAX_PATH - 1] = L'\0';

    _snwprintf(g_dllPath, MAX_PATH, L"%s\\WebView2Loader.dll", g_appDir);
    g_dllPath[MAX_PATH - 1] = L'\0';

    _snwprintf(g_userDataDir, MAX_PATH, L"%s\\WebView2Data", g_appDir);
    g_userDataDir[MAX_PATH - 1] = L'\0';
    CreateDirectoryW(g_userDataDir, NULL);

    return TRUE;
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    g_hInst = hInstance;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    PrepareLocalAppDataPaths();

    if (!ExtractResourceToFile(IDR_APP_HTML, g_htmlPath)) {
        MessageBoxW(NULL, L"No se pudo extraer la aplicación HTML local.", L"Biorreactor", MB_ICONERROR | MB_OK);
        CoUninitialize();
        return 1;
    }

    BOOL dllReady = ExtractResourceToFile(IDR_WEBVIEW2_DLL, g_dllPath);

    HBRUSH hDarkBrush = CreateSolidBrush(RGB(0x1d, 0x1c, 0x19));
    HICON hIconBig = LoadIconW(hInstance, MAKEINTRESOURCEW(IDI_APPICON));
    HICON hIconSmall = (HICON)LoadImageW(
        hInstance,
        MAKEINTRESOURCEW(IDI_APPICON),
        IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON),
        LR_DEFAULTCOLOR);

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = hIconBig;
    wc.hIconSm = hIconSmall ? hIconSmall : hIconBig;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = hDarkBrush;
    wc.lpszClassName = L"BiorreactorNativeHostWnd";

    if (!RegisterClassExW(&wc)) {
        DeleteObject(hDarkBrush);
        CoUninitialize();
        return 1;
    }

    RECT rcWork;
    if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &rcWork, 0)) {
        rcWork.left = 0;
        rcWork.top = 0;
        rcWork.right = GetSystemMetrics(SM_CXSCREEN);
        rcWork.bottom = GetSystemMetrics(SM_CYSCREEN);
    }

    int workW = rcWork.right - rcWork.left;
    int workH = rcWork.bottom - rcWork.top;
    int winW = (int)(workW * 0.90);
    int winH = (int)(workH * 0.90);
    if (winW > 1420) winW = 1420;
    if (winH > 940) winH = 940;
    if (winW < 640) winW = workW;
    if (winH < 480) winH = workH;

    int posX = rcWork.left + (workW - winW) / 2;
    int posY = rcWork.top + (workH - winH) / 2;

    g_hwnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"Biorreactor con serpentín helicoidal",
        WS_OVERLAPPEDWINDOW,
        posX,
        posY,
        winW,
        winH,
        NULL,
        NULL,
        hInstance,
        NULL);

    if (!g_hwnd) {
        DeleteObject(hDarkBrush);
        CoUninitialize();
        return 1;
    }

    EnableDarkTitleBar(g_hwnd);

    if (!dllReady || !InitializeWebView2()) {
        LaunchBrowserFallback();
    } else {
        ShowWindow(g_hwnd, nCmdShow);
        UpdateWindow(g_hwnd);
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (g_hWebView2Loader) {
        FreeLibrary(g_hWebView2Loader);
        g_hWebView2Loader = NULL;
    }
    DeleteObject(hDarkBrush);
    CoUninitialize();
    return (int)msg.wParam;
}
