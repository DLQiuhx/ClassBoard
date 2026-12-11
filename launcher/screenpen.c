/* ClassBoard 屏幕批注
 *
 * 一个很小的 Win32 顶层透明批注层：常驻托盘，Ctrl+Alt+A 在任意窗口上圈画。
 * 不注入其它进程、不修改被批注的软件，只是在屏幕最上层画一层透明笔迹。
 */
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <wchar.h>
#include "screenpen.h"

#ifndef MOD_NOREPEAT
#define MOD_NOREPEAT 0x4000
#endif

#define PEN_APP         L"ClassBoard 屏幕批注"
#define PEN_MUTEX       L"ClassBoardScreenPen_v19"
#define WM_PEN_TRAY     (WM_APP + 10)
#define HOTKEY_ID       1
#define BAR_W           480
#define BAR_H           58
#define BAR_RADIUS      16
#define MAX_STROKES     1200
/* 透明批注层也要能被鼠标命中：背景保留 1/255 的 alpha（近黑，肉眼看不出） */
#define CLEAR_ARGB      0x01000000u

#define ID_COLOR0       100
#define ID_COLOR1       101
#define ID_COLOR2       102
#define ID_COLOR3       103
#define ID_COLOR4       104
#define ID_WIDTH0       200
#define ID_WIDTH1       201
#define ID_WIDTH2       202
#define ID_ERASER       300
#define ID_UNDO         301
#define ID_CLEAR        302
#define ID_SAVE         303
#define ID_CLOSE        304
#define IDM_TOGGLE      1001
#define IDM_EXIT        1002

typedef struct {
  POINT *pts;
  int n;
  int cap;
  COLORREF color;
  int width;
  int erase;
} Stroke;

static HINSTANCE g_inst;
static HWND g_overlay, g_bar;
static BOOL g_active, g_drawing;
static ULONG_PTR g_gdi_token;
static GpGraphics *g_gfx;
static HDC g_memdc;
static HBITMAP g_dib, g_oldbm;
static void *g_bits;
static int g_sw, g_sh;
static Stroke **g_strokes;
static int g_nstroke, g_capstroke;
static Stroke *g_cur;
static int g_color = RGB(229, 72, 77);
static int g_width = 6;
static int g_eraser = 0;
static NOTIFYICONDATAW g_nid;
static BOOL g_tray;

static const COLORREF PEN_COLORS[5] = {
  RGB(31, 35, 40), RGB(229, 72, 77), RGB(44, 107, 237), RGB(245, 179, 1), RGB(255, 255, 255)
};
static const int PEN_WIDTHS[3] = { 3, 6, 10 };

static ARGB to_argb(COLORREF c) {
  return 0xFF000000u | ((ARGB)GetRValue(c) << 16) | ((ARGB)GetGValue(c) << 8) | (ARGB)GetBValue(c);
}

/* ---------------- 笔迹数据 ---------------- */

static void free_stroke(Stroke *s) {
  if (!s) return;
  free(s->pts);
  free(s);
}

static void clear_strokes(void) {
  int i;
  for (i = 0; i < g_nstroke; i++) free_stroke(g_strokes[i]);
  g_nstroke = 0;
  g_cur = NULL;
  g_drawing = FALSE;
  if (g_gfx) GdipGraphicsClear(g_gfx, CLEAR_ARGB);
}

static Stroke *new_stroke(int x, int y) {
  Stroke *s;
  if (g_nstroke >= MAX_STROKES) {
    free_stroke(g_strokes[0]);
    memmove(g_strokes, g_strokes + 1, sizeof(Stroke *) * (MAX_STROKES - 1));
    g_nstroke--;
  }
  if (g_nstroke >= g_capstroke) {
    int nc = g_capstroke ? g_capstroke * 2 : 64;
    Stroke **np = (Stroke **)realloc(g_strokes, sizeof(Stroke *) * nc);
    if (!np) return NULL;
    g_strokes = np;
    g_capstroke = nc;
  }
  s = (Stroke *)calloc(1, sizeof(Stroke));
  if (!s) return NULL;
  s->color = (COLORREF)g_color;
  s->width = g_eraser ? 28 : g_width;
  s->erase = g_eraser;
  s->cap = 128;
  s->pts = (POINT *)malloc(sizeof(POINT) * s->cap);
  if (!s->pts) { free(s); return NULL; }
  s->pts[0].x = x;
  s->pts[0].y = y;
  s->n = 1;
  g_strokes[g_nstroke++] = s;
  g_cur = s;
  return s;
}

static void add_point(Stroke *s, int x, int y) {
  if (!s) return;
  if (s->n > 0) {
    POINT p = s->pts[s->n - 1];
    if (abs(x - p.x) < 1 && abs(y - p.y) < 1) return;
  }
  if (s->n >= s->cap) {
    int nc = s->cap * 2;
    POINT *np = (POINT *)realloc(s->pts, sizeof(POINT) * nc);
    if (!np) return;
    s->pts = np;
    s->cap = nc;
  }
  s->pts[s->n].x = x;
  s->pts[s->n].y = y;
  s->n++;
}

/* ---------------- 绘制 ---------------- */

static void draw_dot(Stroke *s, POINT p) {
  GpSolidFill *brush = NULL;
  REAL r;
  if (!s || !g_gfx) return;
  r = (REAL)s->width / 2.0f;
  GdipSetCompositingMode(g_gfx, s->erase ? CompositingModeSourceCopy : CompositingModeSourceOver);
  GdipCreateSolidFill(s->erase ? CLEAR_ARGB : to_argb(s->color), &brush);
  if (brush) {
    GdipFillEllipse(g_gfx, (GpBrush *)brush, (REAL)p.x - r, (REAL)p.y - r, r * 2, r * 2);
    GdipDeleteBrush((GpBrush *)brush);
  }
  GdipSetCompositingMode(g_gfx, CompositingModeSourceOver);
}

static void draw_segment(Stroke *s, POINT a, POINT b) {
  if (!s || !g_gfx) return;
  if (s->erase) {
    /* 橡皮：沿路径连续盖透明圆点，把已有 alpha 直接清掉 */
    int dx = b.x - a.x, dy = b.y - a.y;
    int dist = (int)(sqrt((double)dx * dx + (double)dy * dy) + 0.5);
    int step = s->width / 3;
    int i, n;
    if (step < 2) step = 2;
    n = dist / step;
    if (n < 1) n = 1;
    for (i = 1; i <= n; i++) {
      POINT p;
      p.x = a.x + dx * i / n;
      p.y = a.y + dy * i / n;
      draw_dot(s, p);
    }
    return;
  }
  {
    GpPen *pen = NULL;
    GdipCreatePen1(to_argb(s->color), (REAL)s->width, UnitPixel, &pen);
    if (pen) {
      GdipSetPenStartCap(pen, LineCapRound);
      GdipSetPenEndCap(pen, LineCapRound);
      GdipSetPenLineJoin(pen, LineJoinRound);
      GdipSetCompositingMode(g_gfx, CompositingModeSourceOver);
      GdipDrawLine(g_gfx, pen, (REAL)a.x, (REAL)a.y, (REAL)b.x, (REAL)b.y);
      GdipDeletePen(pen);
    }
  }
}

static void redraw_all(void) {
  int i, j;
  if (!g_gfx) return;
  GdipGraphicsClear(g_gfx, CLEAR_ARGB);
  for (i = 0; i < g_nstroke; i++) {
    Stroke *s = g_strokes[i];
    if (!s || s->n < 1) continue;
    if (s->erase) GdipSetCompositingMode(g_gfx, CompositingModeSourceCopy);
    else GdipSetCompositingMode(g_gfx, CompositingModeSourceOver);
    if (s->n == 1) draw_dot(s, s->pts[0]);
    for (j = 1; j < s->n; j++) draw_segment(s, s->pts[j - 1], s->pts[j]);
  }
  GdipSetCompositingMode(g_gfx, CompositingModeSourceOver);
}

static void present_overlay(void) {
  HDC screen;
  POINT pt = { 0, 0 };
  SIZE sz;
  POINT src = { 0, 0 };
  BLENDFUNCTION bf;
  if (!g_overlay || !g_memdc) return;
  sz.cx = g_sw;
  sz.cy = g_sh;
  bf.BlendOp = AC_SRC_OVER;
  bf.BlendFlags = 0;
  bf.SourceConstantAlpha = 255;
  bf.AlphaFormat = AC_SRC_ALPHA;
  screen = GetDC(NULL);
  UpdateLayeredWindow(g_overlay, screen, &pt, &sz, g_memdc, &src, 0, &bf, ULW_ALPHA);
  ReleaseDC(NULL, screen);
}

/* ---------------- 画布 ---------------- */

static void destroy_surface(void) {
  if (g_gfx) { GdipDeleteGraphics(g_gfx); g_gfx = NULL; }
  if (g_memdc) {
    if (g_oldbm) SelectObject(g_memdc, g_oldbm);
    DeleteDC(g_memdc);
    g_memdc = NULL;
  }
  if (g_dib) { DeleteObject(g_dib); g_dib = NULL; }
  g_oldbm = NULL;
  g_bits = NULL;
}

static BOOL create_surface(void) {
  BITMAPINFO bmi;
  HDC screen;
  destroy_surface();
  g_sw = GetSystemMetrics(SM_CXSCREEN);
  g_sh = GetSystemMetrics(SM_CYSCREEN);
  if (g_sw < 100 || g_sh < 100) return FALSE;
  ZeroMemory(&bmi, sizeof(bmi));
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = g_sw;
  bmi.bmiHeader.biHeight = -g_sh;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;
  screen = GetDC(NULL);
  g_dib = CreateDIBSection(screen, &bmi, DIB_RGB_COLORS, &g_bits, NULL, 0);
  g_memdc = CreateCompatibleDC(screen);
  ReleaseDC(NULL, screen);
  if (!g_dib || !g_memdc) { destroy_surface(); return FALSE; }
  g_oldbm = (HBITMAP)SelectObject(g_memdc, g_dib);
  if (!g_bits) { destroy_surface(); return FALSE; }
  ZeroMemory(g_bits, (size_t)g_sw * g_sh * 4);
  if (GdipCreateFromHDC(g_memdc, &g_gfx) != Ok || !g_gfx) { destroy_surface(); return FALSE; }
  GdipSetSmoothingMode(g_gfx, SmoothingModeAntiAlias);
  GdipSetPixelOffsetMode(g_gfx, PixelOffsetModeHalf);
  GdipSetCompositingQuality(g_gfx, CompositingQualityHighSpeed);
  GdipGraphicsClear(g_gfx, CLEAR_ARGB);
  return TRUE;
}

/* ---------------- 工具栏 ---------------- */

typedef struct { RECT r; int id; } HitBox;
static HitBox g_hits[20];
static int g_nhit;

static void add_hit(int x, int y, int w, int h, int id) {
  if (g_nhit >= 20) return;
  g_hits[g_nhit].r.left = x;
  g_hits[g_nhit].r.top = y;
  g_hits[g_nhit].r.right = x + w;
  g_hits[g_nhit].r.bottom = y + h;
  g_hits[g_nhit].id = id;
  g_nhit++;
}

static void bar_round_rect(HDC hdc, int l, int t, int r, int b, int rad) {
  RoundRect(hdc, l, t, r, b, rad, rad);
}

static void bar_icon_eraser(HDC hdc, int cx, int cy, COLORREF c) {
  HPEN pen = CreatePen(PS_SOLID, 2, c);
  HBRUSH br = CreateSolidBrush(RGB(255, 255, 255));
  HPEN op = (HPEN)SelectObject(hdc, pen);
  HBRUSH ob = (HBRUSH)SelectObject(hdc, br);
  POINT p[4];
  p[0].x = cx - 8; p[0].y = cy + 2;
  p[1].x = cx + 1; p[1].y = cy - 8;
  p[2].x = cx + 8; p[2].y = cy - 1;
  p[3].x = cx - 1; p[3].y = cy + 8;
  Polygon(hdc, p, 4);
  MoveToEx(hdc, cx - 4, cy - 1, NULL);
  LineTo(hdc, cx + 4, cy + 6);
  SelectObject(hdc, op);
  SelectObject(hdc, ob);
  DeleteObject(pen);
  DeleteObject(br);
}

static void bar_icon_undo(HDC hdc, int cx, int cy, COLORREF c) {
  HPEN pen = CreatePen(PS_SOLID, 2, c);
  HPEN op = (HPEN)SelectObject(hdc, pen);
  Arc(hdc, cx - 8, cy - 7, cx + 8, cy + 7, cx - 7, cy + 1, cx + 3, cy - 7);
  MoveToEx(hdc, cx - 8, cy - 2, NULL);
  LineTo(hdc, cx - 8, cy + 3);
  MoveToEx(hdc, cx - 8, cy + 3, NULL);
  LineTo(hdc, cx - 3, cy + 2);
  SelectObject(hdc, op);
  DeleteObject(pen);
}

static void bar_icon_clear(HDC hdc, int cx, int cy, COLORREF c) {
  HPEN pen = CreatePen(PS_SOLID, 2, c);
  HPEN op = (HPEN)SelectObject(hdc, pen);
  MoveToEx(hdc, cx - 7, cy - 5, NULL);
  LineTo(hdc, cx + 7, cy - 5);
  MoveToEx(hdc, cx - 3, cy - 8, NULL);
  LineTo(hdc, cx + 3, cy - 8);
  MoveToEx(hdc, cx - 3, cy - 8, NULL);
  LineTo(hdc, cx - 3, cy - 5);
  MoveToEx(hdc, cx + 3, cy - 8, NULL);
  LineTo(hdc, cx + 3, cy - 5);
  Rectangle(hdc, cx - 5, cy - 5, cx + 5, cy + 8);
  MoveToEx(hdc, cx - 2, cy - 1, NULL);
  LineTo(hdc, cx - 2, cy + 5);
  MoveToEx(hdc, cx + 2, cy - 1, NULL);
  LineTo(hdc, cx + 2, cy + 5);
  SelectObject(hdc, op);
  DeleteObject(pen);
}

static void bar_icon_save(HDC hdc, int cx, int cy, COLORREF c) {
  HPEN pen = CreatePen(PS_SOLID, 2, c);
  HPEN op = (HPEN)SelectObject(hdc, pen);
  MoveToEx(hdc, cx, cy - 8, NULL);
  LineTo(hdc, cx, cy + 3);
  MoveToEx(hdc, cx - 5, cy - 2, NULL);
  LineTo(hdc, cx, cy + 3);
  MoveToEx(hdc, cx + 5, cy - 2, NULL);
  LineTo(hdc, cx, cy + 3);
  MoveToEx(hdc, cx - 8, cy + 5, NULL);
  LineTo(hdc, cx - 8, cy + 8);
  LineTo(hdc, cx + 8, cy + 8);
  LineTo(hdc, cx + 8, cy + 5);
  SelectObject(hdc, op);
  DeleteObject(pen);
}

static void bar_icon_close(HDC hdc, int cx, int cy, COLORREF c) {
  HPEN pen = CreatePen(PS_SOLID, 2, c);
  HPEN op = (HPEN)SelectObject(hdc, pen);
  MoveToEx(hdc, cx - 6, cy - 6, NULL);
  LineTo(hdc, cx + 6, cy + 6);
  MoveToEx(hdc, cx + 6, cy - 6, NULL);
  LineTo(hdc, cx - 6, cy + 6);
  SelectObject(hdc, op);
  DeleteObject(pen);
}

static void paint_bar(HWND hwnd) {
  PAINTSTRUCT ps;
  HDC hdc = BeginPaint(hwnd, &ps);
  HDC mem;
  HBITMAP bmp, old;
  RECT rc;
  HBRUSH bg, border;
  int i;
  int y = BAR_H / 2;

  GetClientRect(hwnd, &rc);
  mem = CreateCompatibleDC(hdc);
  bmp = CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
  old = (HBITMAP)SelectObject(mem, bmp);

  bg = CreateSolidBrush(RGB(255, 255, 255));
  FillRect(mem, &rc, bg);
  DeleteObject(bg);

  border = CreateSolidBrush(RGB(229, 232, 238));
  FrameRect(mem, &rc, border);
  DeleteObject(border);

  g_nhit = 0;
  /* 5 个颜色 */
  for (i = 0; i < 5; i++) {
    int cx = 24 + i * 30;
    HBRUSH b = CreateSolidBrush(PEN_COLORS[i]);
    HPEN p = CreatePen(PS_SOLID, 1, (PEN_COLORS[i] == RGB(255, 255, 255)) ? RGB(190, 196, 206) : PEN_COLORS[i]);
    HBRUSH ob = (HBRUSH)SelectObject(mem, b);
    HPEN op = (HPEN)SelectObject(mem, p);
    Ellipse(mem, cx - 10, y - 10, cx + 10, y + 10);
    SelectObject(mem, ob);
    SelectObject(mem, op);
    DeleteObject(b);
    DeleteObject(p);
    if (PEN_COLORS[i] == (COLORREF)g_color) {
      HPEN ring = CreatePen(PS_SOLID, 2, RGB(44, 107, 237));
      HPEN oring = (HPEN)SelectObject(mem, ring);
      HBRUSH onull = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
      Ellipse(mem, cx - 14, y - 14, cx + 14, y + 14);
      SelectObject(mem, onull);
      SelectObject(mem, oring);
      DeleteObject(ring);
    }
    add_hit(cx - 16, y - 16, 32, 32, ID_COLOR0 + i);
  }

  /* 分隔 */
  {
    HPEN sep = CreatePen(PS_SOLID, 1, RGB(233, 235, 240));
    HPEN osep = (HPEN)SelectObject(mem, sep);
    MoveToEx(mem, 164, 15, NULL); LineTo(mem, 164, BAR_H - 15);
    MoveToEx(mem, 258, 15, NULL); LineTo(mem, 258, BAR_H - 15);
    SelectObject(mem, osep);
    DeleteObject(sep);
  }

  /* 3 档粗细 */
  for (i = 0; i < 3; i++) {
    int cx = 180 + i * 30;
    int d = PEN_WIDTHS[i];
    HBRUSH b = CreateSolidBrush(RGB(63, 70, 80));
    HBRUSH ob = (HBRUSH)SelectObject(mem, b);
    HPEN onull = (HPEN)SelectObject(mem, GetStockObject(NULL_PEN));
    Ellipse(mem, cx - d / 2, y - d / 2, cx + d / 2 + 1, y + d / 2 + 1);
    SelectObject(mem, ob);
    SelectObject(mem, onull);
    DeleteObject(b);
    if (PEN_WIDTHS[i] == g_width) {
      HPEN ring = CreatePen(PS_SOLID, 2, RGB(44, 107, 237));
      HPEN oring = (HPEN)SelectObject(mem, ring);
      HBRUSH onullb = (HBRUSH)SelectObject(mem, GetStockObject(NULL_BRUSH));
      Ellipse(mem, cx - 13, y - 13, cx + 13, y + 13);
      SelectObject(mem, onullb);
      SelectObject(mem, oring);
      DeleteObject(ring);
    }
    add_hit(cx - 16, y - 16, 32, 32, ID_WIDTH0 + i);
  }

  /* 动作按钮 */
  {
    int cx[5] = { 276, 314, 352, 390, 428 };
    COLORREF ic = RGB(63, 70, 80);
    if (g_eraser) {
      HBRUSH sb = CreateSolidBrush(RGB(236, 241, 253));
      HPEN sp = CreatePen(PS_SOLID, 1, RGB(198, 214, 248));
      HBRUSH ob = (HBRUSH)SelectObject(mem, sb);
      HPEN op = (HPEN)SelectObject(mem, sp);
      bar_round_rect(mem, cx[0] - 17, y - 17, cx[0] + 17, y + 17, 10);
      SelectObject(mem, ob); SelectObject(mem, op);
      DeleteObject(sb); DeleteObject(sp);
      ic = RGB(44, 107, 237);
    }
    bar_icon_eraser(mem, cx[0], y, ic);
    bar_icon_undo(mem, cx[1], y, RGB(63, 70, 80));
    bar_icon_clear(mem, cx[2], y, RGB(63, 70, 80));
    bar_icon_save(mem, cx[3], y, RGB(63, 70, 80));
    bar_icon_close(mem, cx[4], y, RGB(63, 70, 80));
    add_hit(cx[0] - 18, y - 18, 36, 36, ID_ERASER);
    add_hit(cx[1] - 18, y - 18, 36, 36, ID_UNDO);
    add_hit(cx[2] - 18, y - 18, 36, 36, ID_CLEAR);
    add_hit(cx[3] - 18, y - 18, 36, 36, ID_SAVE);
    add_hit(cx[4] - 18, y - 18, 36, 36, ID_CLOSE);
  }

  BitBlt(hdc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
  SelectObject(mem, old);
  DeleteObject(bmp);
  DeleteDC(mem);
  EndPaint(hwnd, &ps);
}

static int hit_test(int x, int y) {
  int i;
  for (i = 0; i < g_nhit; i++) {
    if (x >= g_hits[i].r.left && x < g_hits[i].r.right &&
        y >= g_hits[i].r.top && y < g_hits[i].r.bottom) return g_hits[i].id;
  }
  return 0;
}

static void position_bar(void) {
  RECT wa;
  int x, y;
  if (!g_bar) return;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
  x = wa.left + ((wa.right - wa.left) - BAR_W) / 2;
  y = wa.bottom - BAR_H - 18;
  SetWindowPos(g_bar, HWND_TOPMOST, x, y, BAR_W, BAR_H,
               SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

/* ---------------- 保存 PNG ---------------- */

static int get_encoder_clsid(const WCHAR *mime, CLSID *clsid) {
  UINT num = 0, size = 0, i;
  ImageCodecInfo *info;
  if (GdipGetImageEncodersSize(&num, &size) != Ok || size == 0) return 0;
  info = (ImageCodecInfo *)malloc(size);
  if (!info) return 0;
  if (GdipGetImageEncoders(num, size, info) != Ok) { free(info); return 0; }
  for (i = 0; i < num; i++) {
    if (wcscmp(info[i].MimeType, mime) == 0) {
      *clsid = info[i].Clsid;
      free(info);
      return 1;
    }
  }
  free(info);
  return 0;
}

static void save_png(void) {
  WCHAR pics[MAX_PATH], dir[MAX_PATH], file[MAX_PATH];
  SYSTEMTIME st;
  HDC screen = NULL, mem = NULL;
  HBITMAP cap = NULL, old = NULL;
  BLENDFUNCTION bf;
  GpBitmap *bmp = NULL;
  CLSID png;
  int ok = 0;

  if (!g_active || !g_memdc) return;
  if (g_cur) { g_cur = NULL; g_drawing = FALSE; }

  /* 先隐藏批注层，截干净的底图，再把带 alpha 的笔迹叠上去 */
  ShowWindow(g_bar, SW_HIDE);
  ShowWindow(g_overlay, SW_HIDE);
  Sleep(80);

  screen = GetDC(NULL);
  mem = CreateCompatibleDC(screen);
  cap = CreateCompatibleBitmap(screen, g_sw, g_sh);
  old = (HBITMAP)SelectObject(mem, cap);
  BitBlt(mem, 0, 0, g_sw, g_sh, screen, 0, 0, SRCCOPY);

  bf.BlendOp = AC_SRC_OVER;
  bf.BlendFlags = 0;
  bf.SourceConstantAlpha = 255;
  bf.AlphaFormat = AC_SRC_ALPHA;
  AlphaBlend(mem, 0, 0, g_sw, g_sh, g_memdc, 0, 0, g_sw, g_sh, bf);

  ShowWindow(g_overlay, SW_SHOWNOACTIVATE);
  SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, g_sw, g_sh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
  present_overlay();
  ShowWindow(g_bar, SW_SHOWNOACTIVATE);
  position_bar();

  if (SHGetFolderPathW(NULL, CSIDL_MYPICTURES | CSIDL_FLAG_CREATE, NULL, SHGFP_TYPE_CURRENT, pics) == S_OK) {
    _snwprintf(dir, MAX_PATH, L"%s\\ClassBoard", pics);
    dir[MAX_PATH - 1] = 0;
    CreateDirectoryW(dir, NULL);
    GetLocalTime(&st);
    _snwprintf(file, MAX_PATH, L"%s\\屏幕批注-%04d%02d%02d-%02d%02d%02d.png",
               dir, st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    file[MAX_PATH - 1] = 0;
    if (GdipCreateBitmapFromHBITMAP(cap, NULL, &bmp) == Ok && bmp) {
      if (get_encoder_clsid(L"image/png", &png)) {
        ok = (GdipSaveImageToFile((GpImage *)bmp, file, &png, NULL) == Ok);
      }
      GdipDisposeImage((GpImage *)bmp);
    }
  }

  SelectObject(mem, old);
  DeleteObject(cap);
  DeleteDC(mem);
  ReleaseDC(NULL, screen);

  if (ok) {
    WCHAR msg[MAX_PATH + 80];
    _snwprintf(msg, MAX_PATH + 80, L"屏幕批注已保存：\n%s", file);
    msg[MAX_PATH + 79] = 0;
    MessageBoxW(NULL, msg, PEN_APP, MB_OK | MB_ICONINFORMATION | MB_TOPMOST);
  } else {
    MessageBoxW(NULL, L"保存失败：请确认“图片”文件夹可写，或磁盘空间足够。", PEN_APP, MB_OK | MB_ICONWARNING | MB_TOPMOST);
  }
}

/* ---------------- 显示 / 隐藏 ---------------- */

static void show_overlay(void) {
  if (!g_memdc && !create_surface()) {
    MessageBoxW(NULL, L"无法创建屏幕批注层。", PEN_APP, MB_OK | MB_ICONERROR | MB_TOPMOST);
    return;
  }
  clear_strokes();
  g_active = TRUE;
  g_eraser = 0;
  SetWindowPos(g_overlay, HWND_TOPMOST, 0, 0, g_sw, g_sh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
  present_overlay();
  position_bar();
  ShowWindow(g_bar, SW_SHOWNOACTIVATE);
  SetWindowPos(g_bar, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  if (g_bar) InvalidateRect(g_bar, NULL, FALSE);
}

static void hide_overlay(void) {
  g_active = FALSE;
  g_drawing = FALSE;
  g_cur = NULL;
  if (GetCapture() == g_overlay) ReleaseCapture();
  ShowWindow(g_bar, SW_HIDE);
  ShowWindow(g_overlay, SW_HIDE);
  clear_strokes();
}

static void toggle_overlay(void) {
  if (g_active) hide_overlay();
  else show_overlay();
}

/* ---------------- 托盘 ---------------- */

static void tray_add(BOOL notify) {
  ZeroMemory(&g_nid, sizeof(g_nid));
  g_nid.cbSize = sizeof(g_nid);
  g_nid.hWnd = g_overlay;
  g_nid.uID = 1;
  g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  g_nid.uCallbackMessage = WM_PEN_TRAY;
  g_nid.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1));
  if (!g_nid.hIcon) g_nid.hIcon = LoadIconW(NULL, IDI_APPLICATION);
  wcscpy(g_nid.szTip, L"ClassBoard 屏幕批注 · Ctrl+Alt+A");
  if (Shell_NotifyIconW(NIM_ADD, &g_nid)) g_tray = TRUE;
  if (g_tray && notify) {
    g_nid.uFlags |= NIF_INFO;
    wcscpy(g_nid.szInfoTitle, L"屏幕批注已就绪");
    wcscpy(g_nid.szInfo, L"按 Ctrl+Alt+A 可在 PPT、网页或桌面上直接圈画；再按一次结束。");
    g_nid.dwInfoFlags = NIIF_INFO;
    g_nid.uTimeout = 5000;
    Shell_NotifyIconW(NIM_MODIFY, &g_nid);
  }
}

static void tray_remove(void) {
  if (g_tray) {
    Shell_NotifyIconW(NIM_DELETE, &g_nid);
    g_tray = FALSE;
  }
}

static void tray_menu(void) {
  HMENU m = CreatePopupMenu();
  POINT pt;
  if (!m) return;
  AppendMenuW(m, MF_STRING, IDM_TOGGLE, g_active ? L"结束批注 (Ctrl+Alt+A)" : L"开始批注 (Ctrl+Alt+A)");
  AppendMenuW(m, MF_SEPARATOR, 0, NULL);
  AppendMenuW(m, MF_STRING, IDM_EXIT, L"退出屏幕批注");
  GetCursorPos(&pt);
  SetForegroundWindow(g_overlay);
  TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, g_overlay, NULL);
  PostMessageW(g_overlay, WM_NULL, 0, 0);
  DestroyMenu(m);
}

/* ---------------- 窗口过程 ---------------- */

static LRESULT CALLBACK OverlayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
  case WM_MOUSEACTIVATE:
    return MA_NOACTIVATE;
  case WM_SETCURSOR:
    if (LOWORD(lp) == HTCLIENT) {
      SetCursor(LoadCursorW(NULL, g_eraser ? IDC_HAND : IDC_CROSS));
      return TRUE;
    }
    break;
  case WM_LBUTTONDOWN:
    if (!g_active) break;
    {
      POINT p;
      GetCursorPos(&p);
      ScreenToClient(hwnd, &p);
      SetCapture(hwnd);
      g_drawing = TRUE;
      new_stroke(p.x, p.y);
      if (g_cur) draw_dot(g_cur, p);
      present_overlay();
    }
    return 0;
  case WM_MOUSEMOVE:
    if (g_active && g_drawing && g_cur) {
      POINT p;
      POINT prev;
      p.x = GET_X_LPARAM(lp);
      p.y = GET_Y_LPARAM(lp);
      if (g_cur->n > 0) {
        prev = g_cur->pts[g_cur->n - 1];
        if (abs(p.x - prev.x) + abs(p.y - prev.y) >= 1) {
          add_point(g_cur, p.x, p.y);
          if (g_cur->n >= 2) draw_segment(g_cur, g_cur->pts[g_cur->n - 2], g_cur->pts[g_cur->n - 1]);
          present_overlay();
        }
      }
    }
    return 0;
  case WM_LBUTTONUP:
    if (g_drawing) {
      g_drawing = FALSE;
      g_cur = NULL;
      if (GetCapture() == hwnd) ReleaseCapture();
    }
    return 0;
  case WM_CAPTURECHANGED:
    g_drawing = FALSE;
    g_cur = NULL;
    return 0;
  case WM_RBUTTONUP:
    if (g_active) hide_overlay();
    return 0;
  case WM_HOTKEY:
    if (wp == HOTKEY_ID) toggle_overlay();
    return 0;
  case WM_PEN_TRAY:
    if (LOWORD(lp) == WM_RBUTTONUP) tray_menu();
    else if (LOWORD(lp) == WM_LBUTTONDBLCLK) toggle_overlay();
    return 0;
  case WM_COMMAND:
    if (LOWORD(wp) == IDM_TOGGLE) toggle_overlay();
    else if (LOWORD(wp) == IDM_EXIT) PostQuitMessage(0);
    return 0;
  case WM_DISPLAYCHANGE:
    if (g_active) {
      if (create_surface()) {
        SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, g_sw, g_sh, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        redraw_all();
        present_overlay();
        position_bar();
      } else {
        hide_overlay();
      }
    }
    return 0;
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK BarProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
  case WM_MOUSEACTIVATE:
    return MA_NOACTIVATE;
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT:
    paint_bar(hwnd);
    return 0;
  case WM_SETCURSOR:
    if (LOWORD(lp) == HTCLIENT) {
      POINT p;
      GetCursorPos(&p);
      ScreenToClient(hwnd, &p);
      SetCursor(LoadCursorW(NULL, hit_test(p.x, p.y) ? IDC_HAND : IDC_ARROW));
      return TRUE;
    }
    break;
  case WM_LBUTTONDOWN:
    {
      POINT p;
      int id;
      p.x = GET_X_LPARAM(lp);
      p.y = GET_Y_LPARAM(lp);
      id = hit_test(p.x, p.y);
      if (id >= ID_COLOR0 && id <= ID_COLOR4) {
        g_color = PEN_COLORS[id - ID_COLOR0];
        g_eraser = 0;
        InvalidateRect(hwnd, NULL, FALSE);
      } else if (id >= ID_WIDTH0 && id <= ID_WIDTH2) {
        g_width = PEN_WIDTHS[id - ID_WIDTH0];
        g_eraser = 0;
        InvalidateRect(hwnd, NULL, FALSE);
      } else if (id == ID_ERASER) {
        g_eraser = !g_eraser;
        InvalidateRect(hwnd, NULL, FALSE);
      } else if (id == ID_UNDO) {
        if (g_nstroke > 0) {
          free_stroke(g_strokes[--g_nstroke]);
          g_cur = NULL;
          redraw_all();
          present_overlay();
        }
      } else if (id == ID_CLEAR) {
        clear_strokes();
        present_overlay();
      } else if (id == ID_SAVE) {
        save_png();
      } else if (id == ID_CLOSE) {
        hide_overlay();
      }
    }
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

/* ---------------- 入口 ---------------- */

int screenpen_run(int notify) {
  HANDLE mutex;
  WNDCLASSEXW wc;
  MSG msg;
  GdiplusStartupInput gsi;
  int hotkey_ok = 0;

  SetLastError(0);
  mutex = CreateMutexW(NULL, TRUE, PEN_MUTEX);
  if (!mutex) return 0;
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    CloseHandle(mutex);
    return 0;
  }

  g_inst = GetModuleHandleW(NULL);
  SetProcessDPIAware();

  ZeroMemory(&gsi, sizeof(gsi));
  gsi.GdiplusVersion = 1;
  if (GdiplusStartup(&g_gdi_token, &gsi, NULL) != Ok) {
    CloseHandle(mutex);
    return 0;
  }

  ZeroMemory(&wc, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = OverlayProc;
  wc.hInstance = g_inst;
  wc.hCursor = LoadCursorW(NULL, IDC_CROSS);
  wc.hbrBackground = NULL;
  wc.lpszClassName = L"ClassBoardPenOverlay";
  if (!RegisterClassExW(&wc)) {
    GdiplusShutdown(g_gdi_token);
    CloseHandle(mutex);
    return 0;
  }

  ZeroMemory(&wc, sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = BarProc;
  wc.hInstance = g_inst;
  wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
  wc.hbrBackground = NULL;
  wc.lpszClassName = L"ClassBoardPenBar";
  if (!RegisterClassExW(&wc)) {
    GdiplusShutdown(g_gdi_token);
    CloseHandle(mutex);
    return 0;
  }

  g_overlay = CreateWindowExW(
    WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
    L"ClassBoardPenOverlay", PEN_APP, WS_POPUP,
    0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
    NULL, NULL, g_inst, NULL);
  g_bar = CreateWindowExW(
    WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
    L"ClassBoardPenBar", PEN_APP, WS_POPUP,
    0, 0, BAR_W, BAR_H, NULL, NULL, g_inst, NULL);
  if (!g_overlay || !g_bar) {
    if (g_overlay) DestroyWindow(g_overlay);
    if (g_bar) DestroyWindow(g_bar);
    GdiplusShutdown(g_gdi_token);
    CloseHandle(mutex);
    return 0;
  }
  SetWindowRgn(g_bar, CreateRoundRectRgn(0, 0, BAR_W + 1, BAR_H + 1, BAR_RADIUS, BAR_RADIUS), TRUE);

  tray_add(notify ? TRUE : FALSE);
  hotkey_ok = RegisterHotKey(g_overlay, HOTKEY_ID, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'A');
  (void)hotkey_ok;

  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  UnregisterHotKey(g_overlay, HOTKEY_ID);
  tray_remove();
  destroy_surface();
  clear_strokes();
  free(g_strokes);
  g_strokes = NULL;
  if (g_bar) DestroyWindow(g_bar);
  if (g_overlay) DestroyWindow(g_overlay);
  GdiplusShutdown(g_gdi_token);
  CloseHandle(mutex);
  return 0;
}
