/* ClassBoard Windows 启动器
 * 把内嵌的 ClassBoard.html 释放到 %LOCALAPPDATA%\ClassBoard\，
 * 再用系统自带的 Edge / Chrome 以应用窗口方式打开。
 * 不依赖 WebView2 SDK，Win10 x64 自带 Edge 即可运行。
 */
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <shlobj.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdint.h>

extern const unsigned char html_start[];
extern const unsigned char html_end[];

static size_t html_size(void) { return (size_t)(html_end - html_start); }

static BOOL file_exists(const wchar_t *path) {
  DWORD a = GetFileAttributesW(path);
  return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

/* 已存在的文件大小与开头内容都一致时直接复用，避免覆盖正被浏览器占用的文件 */
static BOOL same_content(const wchar_t *path) {
  HANDLE h;
  LARGE_INTEGER sz;
  unsigned char head[1024];
  DWORD got = 0;
  size_t n = html_size();
  if (n < sizeof(head)) return FALSE;
  h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return FALSE;
  if (!GetFileSizeEx(h, &sz) || (size_t)sz.QuadPart != n) { CloseHandle(h); return FALSE; }
  if (!ReadFile(h, head, (DWORD)sizeof(head), &got, NULL) || got != sizeof(head)) { CloseHandle(h); return FALSE; }
  CloseHandle(h);
  return memcmp(head, html_start, sizeof(head)) == 0;
}

static BOOL write_html(const wchar_t *path) {
  HANDLE h;
  const unsigned char *p = html_start;
  size_t left = html_size();
  h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return FALSE;
  while (left > 0) {
    DWORD chunk = (DWORD)(left > (1u << 20) ? (1u << 20) : left);
    DWORD written = 0;
    if (!WriteFile(h, p, chunk, &written, NULL) || written != chunk) {
      CloseHandle(h);
      return FALSE;
    }
    p += chunk;
    left -= chunk;
  }
  CloseHandle(h);
  return TRUE;
}

static void make_url(const wchar_t *path, wchar_t *out, size_t cap) {
  char utf8[MAX_PATH * 4];
  wchar_t *o = out;
  int i;
  size_t used = 4;
  if (cap < 8) return;
  WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, (int)sizeof(utf8), NULL, NULL);
  wcscpy(o, L"file:///");
  o += 8;
  for (i = 0; utf8[i] && used + 4 < cap; i++) {
    unsigned char c = (unsigned char)utf8[i];
    BOOL plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                  c == '-' || c == '_' || c == '.' || c == '~' || c == '/' || c == ':';
    if (c == '\\') c = '/';
    if (plain || c == '/') {
      *o++ = (wchar_t)c;
      used++;
    } else {
      *o++ = L'%';
      *o++ = L"0123456789ABCDEF"[(c >> 4) & 15];
      *o++ = L"0123456789ABCDEF"[c & 15];
      used += 3;
    }
  }
  *o = 0;
}

static BOOL browser_in(const wchar_t *env, const wchar_t *sub, wchar_t *out, size_t cap) {
  wchar_t base[MAX_PATH];
  if (!GetEnvironmentVariableW(env, base, MAX_PATH)) return FALSE;
  _snwprintf(out, cap, L"%s\\%s", base, sub);
  out[cap - 1] = 0;
  return file_exists(out);
}

static BOOL find_browser(wchar_t *out, size_t cap, BOOL *is_edge) {
  const wchar_t *edge = L"Microsoft\\Edge\\Application\\msedge.exe";
  const wchar_t *chrome = L"Google\\Chrome\\Application\\chrome.exe";
  if (browser_in(L"ProgramFiles(x86)", edge, out, cap) ||
      browser_in(L"ProgramFiles", edge, out, cap) ||
      browser_in(L"LOCALAPPDATA", edge, out, cap)) { *is_edge = TRUE; return TRUE; }
  if (browser_in(L"ProgramFiles", chrome, out, cap) ||
      browser_in(L"ProgramFiles(x86)", chrome, out, cap) ||
      browser_in(L"LOCALAPPDATA", chrome, out, cap)) { *is_edge = FALSE; return TRUE; }
  return FALSE;
}

static void fail(const wchar_t *msg) {
  MessageBoxW(NULL, msg, L"ClassBoard", MB_OK | MB_ICONERROR);
}

int wmain(int argc, wchar_t **argv) {
  wchar_t dir[MAX_PATH * 2], target[MAX_PATH * 2], fallback[MAX_PATH * 2], url[MAX_PATH * 8];
  wchar_t edge[MAX_PATH * 2];
  BOOL extract = FALSE, is_edge = FALSE;
  wchar_t local[MAX_PATH];
  int i;

  for (i = 1; i < argc; i++) {
    if (wcscmp(argv[i], L"--extract") == 0 || wcscmp(argv[i], L"-x") == 0) extract = TRUE;
  }

  if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, NULL, SHGFP_TYPE_CURRENT, local))) {
    _snwprintf(dir, MAX_PATH * 2, L"%s\\ClassBoard", local);
  } else {
    wchar_t tmp[MAX_PATH];
    if (!GetEnvironmentVariableW(L"TEMP", tmp, MAX_PATH)) {
      fail(L"无法定位临时目录。");
      return 2;
    }
    _snwprintf(dir, MAX_PATH * 2, L"%s\\ClassBoard", tmp);
  }
  dir[MAX_PATH * 2 - 1] = 0;
  CreateDirectoryW(dir, NULL);
  _snwprintf(target, MAX_PATH * 2, L"%s\\ClassBoard.html", dir);
  target[MAX_PATH * 2 - 1] = 0;

  if (!same_content(target)) {
    if (!write_html(target)) {
      /* 文件被占用时写副本，至少本次能正常打开 */
      _snwprintf(fallback, MAX_PATH * 2, L"%s\\ClassBoard-run.html", dir);
      fallback[MAX_PATH * 2 - 1] = 0;
      if (!write_html(fallback)) {
        fail(L"无法释放白板文件，请检查磁盘权限或杀毒软件拦截。");
        return 3;
      }
      wcscpy(target, fallback);
    }
  }

  if (extract) {
#ifdef CONSOLE_TEST
    printf("OK\n");
#endif
    return 0;
  }

  make_url(target, url, MAX_PATH * 8);

  if (find_browser(edge, MAX_PATH * 2, &is_edge)) {
    wchar_t args[MAX_PATH * 4];
    _snwprintf(args, MAX_PATH * 4,
               L"--app=\"%s\" --start-fullscreen --disable-pinch --overscroll-history-navigation=0",
               url);
    args[MAX_PATH * 4 - 1] = 0;
    if (ShellExecuteW(NULL, L"open", edge, args, NULL, SW_SHOWNORMAL) > (HINSTANCE)32) return 0;
    /* Edge 启动失败则退回默认浏览器 */
  }

  if (ShellExecuteW(NULL, L"open", target, NULL, NULL, SW_SHOWNORMAL) <= (HINSTANCE)32) {
    fail(L"未能启动浏览器。请确认 Windows 10 已安装 Microsoft Edge。");
    return 4;
  }
  return 0;
}
