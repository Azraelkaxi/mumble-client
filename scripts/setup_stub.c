/* Self-extracting installer stub. The pack script appends a zip and a footer. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <shellapi.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char kMagic[8] = {'M', 'U', 'M', 'S', 'F', 'X', '0', '1'};

static HWND g_hwnd;
static wchar_t g_status[256];

static void pump(void) {
	MSG msg;
	while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
		TranslateMessage(&msg);
		DispatchMessageW(&msg);
	}
}

static void set_status(const wchar_t *text) {
	wcsncpy(g_status, text, 255);
	g_status[255] = L'\0';
	if (g_hwnd) {
		InvalidateRect(g_hwnd, NULL, TRUE);
		UpdateWindow(g_hwnd);
		pump();
	}
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
	if (msg == WM_PAINT) {
		PAINTSTRUCT ps;
		HDC hdc = BeginPaint(hwnd, &ps);
		RECT rc;
		GetClientRect(hwnd, &rc);
		SetBkMode(hdc, TRANSPARENT);
		DrawTextW(hdc, g_status, -1, &rc, DT_CENTER | DT_VCENTER | DT_WORDBREAK);
		EndPaint(hwnd, &ps);
		return 0;
	}
	if (msg == WM_CLOSE) {
		return 0;
	}
	return DefWindowProcW(hwnd, msg, wp, lp);
}

static void show_window(HINSTANCE inst, const wchar_t *title) {
	WNDCLASSW wc;
	ZeroMemory(&wc, sizeof(wc));
	wc.lpfnWndProc = wnd_proc;
	wc.hInstance = inst;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
	wc.lpszClassName = L"MumbleSetupWnd";
	RegisterClassW(&wc);

	int width = 460;
	int height = 140;
	int x = (GetSystemMetrics(SM_CXSCREEN) - width) / 2;
	int y = (GetSystemMetrics(SM_CYSCREEN) - height) / 2;
	g_hwnd = CreateWindowExW(WS_EX_TOPMOST, wc.lpszClassName, title, WS_OVERLAPPED | WS_CAPTION,
							  x, y, width, height, NULL, NULL, inst, NULL);
	ShowWindow(g_hwnd, SW_SHOW);
	UpdateWindow(g_hwnd);
	pump();
}

static void fail(const wchar_t *text) {
	if (g_hwnd) {
		DestroyWindow(g_hwnd);
		g_hwnd = NULL;
	}
	MessageBoxW(NULL, text, L"Mumble", MB_ICONERROR | MB_OK);
}

static DWORD run_and_wait(wchar_t *cmdline) {
	STARTUPINFOW si;
	PROCESS_INFORMATION pi;
	ZeroMemory(&si, sizeof(si));
	ZeroMemory(&pi, sizeof(pi));
	si.cb = sizeof(si);
	si.dwFlags = STARTF_USESHOWWINDOW;
	si.wShowWindow = SW_HIDE;
	if (!CreateProcessW(NULL, cmdline, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
		return (DWORD) -1;
	}
	WaitForSingleObject(pi.hProcess, INFINITE);
	DWORD code = 1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);
	return code;
}

static int read_payload(const wchar_t *selfPath, const wchar_t *zipPath) {
	HANDLE in = CreateFileW(selfPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
							OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if (in == INVALID_HANDLE_VALUE) {
		return 0;
	}

	LARGE_INTEGER fileSize;
	if (!GetFileSizeEx(in, &fileSize) || fileSize.QuadPart < 16) {
		CloseHandle(in);
		return 0;
	}

	struct {
		uint64_t zipSize;
		char magic[8];
	} footer;
	LARGE_INTEGER pos;
	DWORD got = 0;
	pos.QuadPart = fileSize.QuadPart - (LONGLONG) sizeof(footer);
	if (!SetFilePointerEx(in, pos, NULL, FILE_BEGIN) || !ReadFile(in, &footer, sizeof(footer), &got, NULL)
		|| got != sizeof(footer) || memcmp(footer.magic, kMagic, 8) != 0 || footer.zipSize == 0
		|| footer.zipSize > (uint64_t) fileSize.QuadPart - sizeof(footer)) {
		CloseHandle(in);
		return 0;
	}

	pos.QuadPart = fileSize.QuadPart - (LONGLONG) sizeof(footer) - (LONGLONG) footer.zipSize;
	if (!SetFilePointerEx(in, pos, NULL, FILE_BEGIN)) {
		CloseHandle(in);
		return 0;
	}

	HANDLE out = CreateFileW(zipPath, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if (out == INVALID_HANDLE_VALUE) {
		CloseHandle(in);
		return 0;
	}

	uint64_t left = footer.zipSize;
	char *buf = (char *) malloc(1024 * 1024);
	if (!buf) {
		CloseHandle(out);
		CloseHandle(in);
		return 0;
	}
	int ok = 1;
	while (left > 0) {
		DWORD chunk = left > 1024 * 1024 ? 1024 * 1024 : (DWORD) left;
		DWORD n = 0;
		if (!ReadFile(in, buf, chunk, &n, NULL) || n != chunk || !WriteFile(out, buf, n, &got, NULL) || got != n) {
			ok = 0;
			break;
		}
		left -= n;
	}

	free(buf);
	CloseHandle(out);
	CloseHandle(in);
	return ok;
}

static int make_link(const wchar_t *linkPath, const wchar_t *target, const wchar_t *workdir) {
	IShellLinkW *link = NULL;
	IPersistFile *file = NULL;
	int ok = 0;
	HRESULT hr = CoCreateInstance(&CLSID_ShellLink, NULL, CLSCTX_INPROC_SERVER, &IID_IShellLinkW, (void **) &link);
	if (FAILED(hr)) {
		return 0;
	}
	link->lpVtbl->SetPath(link, target);
	link->lpVtbl->SetWorkingDirectory(link, workdir);
	link->lpVtbl->SetIconLocation(link, target, 0);
	link->lpVtbl->SetDescription(link, L"Mumble");
	hr = link->lpVtbl->QueryInterface(link, &IID_IPersistFile, (void **) &file);
	if (SUCCEEDED(hr)) {
		ok = SUCCEEDED(file->lpVtbl->Save(file, linkPath, TRUE));
		file->lpVtbl->Release(file);
	}
	link->lpVtbl->Release(link);
	return ok;
}

static void shortcut_in(int csidl, const wchar_t *name, const wchar_t *target, const wchar_t *workdir) {
	wchar_t folder[MAX_PATH];
	wchar_t linkPath[MAX_PATH];
	if (FAILED(SHGetFolderPathW(NULL, csidl, NULL, 0, folder))) {
		return;
	}
	if (swprintf(linkPath, MAX_PATH, L"%ls\\%ls", folder, name) < 0) {
		return;
	}
	make_link(linkPath, target, workdir);
}

static void remove_tree(const wchar_t *dir) {
	wchar_t buf[MAX_PATH + 2];
	size_t n = wcslen(dir);
	if (n + 2 >= sizeof(buf) / sizeof(buf[0])) {
		return;
	}
	wcscpy(buf, dir);
	buf[n + 1] = L'\0';
	SHFILEOPSTRUCTW op;
	ZeroMemory(&op, sizeof(op));
	op.wFunc = FO_DELETE;
	op.pFrom = buf;
	op.fFlags = FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
	SHFileOperationW(&op);
}

static int parse_target(const wchar_t *cmd, wchar_t *target, size_t targetChars) {
	const wchar_t *p = wcsstr(cmd ? cmd : L"", L"--target");
	if (!p) {
		return 0;
	}
	p += 8;
	while (*p == L' ' || *p == L'=') {
		++p;
	}
	if (*p == L'\0') {
		return 0;
	}
	if (*p == L'"') {
		++p;
		const wchar_t *end = wcschr(p, L'"');
		size_t n = end ? (size_t) (end - p) : wcslen(p);
		if (n == 0 || n >= targetChars) {
			return 0;
		}
		wcsncpy(target, p, n);
		target[n] = L'\0';
		return 1;
	}
	size_t n = 0;
	while (p[n] && p[n] != L' ' && n + 1 < targetChars) {
		target[n] = p[n];
		++n;
	}
	target[n] = L'\0';
	return n > 0;
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE prev, LPWSTR cmd, int show) {
	(void) prev;
	(void) show;

	wchar_t installDir[MAX_PATH];
	wchar_t existingExe[MAX_PATH];
	existingExe[0] = L'\0';
	int explicitTarget = parse_target(cmd, installDir, MAX_PATH);
	int upgrade = 0;
	if (!explicitTarget) {
		wchar_t localApp[MAX_PATH];
		if (FAILED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, localApp))
			|| swprintf(installDir, MAX_PATH, L"%ls\\Mumble", localApp) < 0) {
			fail(L"\u65e0\u6cd5\u786e\u5b9a\u5b89\u88c5\u76ee\u5f55\u3002");
			return 2;
		}
		if (swprintf(existingExe, MAX_PATH, L"%ls\\mumble.exe", installDir) > 0
			&& GetFileAttributesW(existingExe) != INVALID_FILE_ATTRIBUTES) {
			upgrade = 1;
		}
		if (!upgrade) {
			wchar_t prompt[512];
			swprintf(prompt, 512,
					 L"\u5c06\u628a Mumble \u5b89\u88c5\u5230\uff1a\n%ls\n\n\u5b89\u88c5\u540e\u4f1a\u521b\u5efa\u5f00\u59cb\u83dc\u5355\u548c\u684c\u9762\u5feb\u6377\u65b9\u5f0f\u3002\n\u662f\u5426\u7ee7\u7eed\uff1f",
					 installDir);
			if (MessageBoxW(NULL, prompt, L"Mumble", MB_YESNO | MB_ICONQUESTION) != IDYES) {
				return 1;
			}
		}
	}

	show_window(inst, upgrade ? L"\u6b63\u5728\u66f4\u65b0 Mumble" : L"Mumble");
	if (upgrade) {
		set_status(L"\u6b63\u5728\u7b49\u5f85\u65e7\u7248\u672c\u9000\u51fa\u2026");
		for (int i = 0; i < 40; ++i) {
			HANDLE locked = CreateFileW(existingExe, GENERIC_READ | GENERIC_WRITE,
										FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
										FILE_ATTRIBUTE_NORMAL, NULL);
			if (locked != INVALID_HANDLE_VALUE) {
				CloseHandle(locked);
				break;
			}
			if (GetLastError() == ERROR_FILE_NOT_FOUND) {
				break;
			}
			pump();
			Sleep(250);
		}
	}
	set_status(L"\u6b63\u5728\u5b89\u88c5 Mumble\uff0c\u8bf7\u7a0d\u5019\u2026");

	wchar_t selfPath[32768];
	DWORD selfLen = GetModuleFileNameW(NULL, selfPath, 32768);
	if (selfLen == 0 || selfLen >= 32768) {
		fail(L"\u65e0\u6cd5\u5b9a\u4f4d\u5b89\u88c5\u7a0b\u5e8f\u3002");
		return 2;
	}

	wchar_t tempRoot[MAX_PATH];
	wchar_t workDir[MAX_PATH];
	wchar_t zipPath[MAX_PATH];
	wchar_t filesDir[MAX_PATH];
	if (GetTempPathW(MAX_PATH, tempRoot) == 0
		|| swprintf(workDir, MAX_PATH, L"%lsmumble-setup-%lu", tempRoot, GetCurrentProcessId()) < 0
		|| swprintf(zipPath, MAX_PATH, L"%ls\\payload.zip", workDir) < 0
		|| swprintf(filesDir, MAX_PATH, L"%ls\\files", workDir) < 0) {
		fail(L"\u65e0\u6cd5\u521b\u5efa\u4e34\u65f6\u76ee\u5f55\u3002");
		return 2;
	}
	CreateDirectoryW(workDir, NULL);
	CreateDirectoryW(filesDir, NULL);

	int code = 0;
	if (!read_payload(selfPath, zipPath)) {
		fail(L"\u627e\u4e0d\u5230\u5b89\u88c5\u5305\u6570\u636e\u3002");
		code = 2;
		goto cleanup;
	}

	wchar_t sys[MAX_PATH];
	wchar_t command[32768];
	GetSystemDirectoryW(sys, MAX_PATH);
	if (swprintf(command, 32768, L"\"%ls\\tar.exe\" -xf \"%ls\" -C \"%ls\"", sys, zipPath, filesDir) < 0
		|| run_and_wait(command) != 0) {
		fail(L"\u89e3\u538b\u5b89\u88c5\u5305\u5931\u8d25\u3002");
		code = 3;
		goto cleanup;
	}

	CreateDirectoryW(installDir, NULL);
	if (swprintf(command, 32768, L"\"%ls\\robocopy.exe\" \"%ls\" \"%ls\" /E /R:30 /W:1 /NFL /NDL /NJH /NJS /NP", sys, filesDir,
				 installDir)
		< 0) {
		fail(L"\u590d\u5236\u6587\u4ef6\u5931\u8d25\u3002");
		code = 4;
		goto cleanup;
	}
	DWORD copyCode = run_and_wait(command);
	if (copyCode == (DWORD) -1 || copyCode >= 8) {
		fail(L"\u590d\u5236\u6587\u4ef6\u5931\u8d25\u3002\u8bf7\u5148\u9000\u51fa\u6b63\u5728\u8fd0\u884c\u7684 Mumble \u540e\u518d\u8bd5\u3002");
		code = 4;
		goto cleanup;
	}

	wchar_t exePath[MAX_PATH];
	if (swprintf(exePath, MAX_PATH, L"%ls\\mumble.exe", installDir) < 0 || GetFileAttributesW(exePath) == INVALID_FILE_ATTRIBUTES) {
		fail(L"\u5b89\u88c5\u76ee\u5f55\u4e2d\u6ca1\u6709 mumble.exe\u3002");
		code = 5;
		goto cleanup;
	}

	HRESULT com = CoInitialize(NULL);
	shortcut_in(CSIDL_PROGRAMS, L"Mumble.lnk", exePath, installDir);
	shortcut_in(CSIDL_DESKTOPDIRECTORY, L"Mumble.lnk", exePath, installDir);
	if (SUCCEEDED(com)) {
		CoUninitialize();
	}

	if (g_hwnd) {
		DestroyWindow(g_hwnd);
		g_hwnd = NULL;
	}

	if (!explicitTarget) {
		ShellExecuteW(NULL, L"open", exePath, NULL, installDir, SW_SHOWNORMAL);
	}

cleanup:
	remove_tree(workDir);
	return code;
}
