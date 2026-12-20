#include "Window.h"

#include <algorithm>
#include <windowsx.h>

#include "Cube.h"
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

bool Window::Create(const wchar_t* title, int width, int height) {
  width_ = width;
  height_ = height;
  WNDCLASSW wc{};
  wc.hInstance = GetModuleHandleW(nullptr);
  wc.lpfnWndProc = WindowProc;
  wc.lpszClassName = L"JellyCube";
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  if (!RegisterClassW(&wc)) {
    return false;
  }
  DWORD style = WS_OVERLAPPEDWINDOW;
  RECT rect{0, 0, width, height};
  AdjustWindowRect(&rect, style, FALSE);
  handle_ = CreateWindowW(wc.lpszClassName, title, style, CW_USEDEFAULT,
                          CW_USEDEFAULT, rect.right - rect.left,
                          rect.bottom - rect.top, nullptr, nullptr,
                          wc.hInstance, this);
  return handle_ != nullptr;
}

void Window::Show() const { ShowWindow(handle_, SW_SHOW); }
HWND Window::GetHandle() const { return handle_; }
void Window::Redraw() const { InvalidateRect(handle_, nullptr, FALSE); }

bool Window::ProcessMessages() const {
  MSG msg;
  while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
    if (msg.message == WM_QUIT) return false;
    DispatchMessageW(&msg);
  }
  return true;
}

double Window::Scale() const {
  return (std::min)(width_ / 800.0, height_ / 640.0);
}

POINT Window::Project(Vec p) const {
  double scale = Scale();
  double centerX = width_ / 2.0;
  double groundY = height_ - 75.0 * scale;
  double pixelsPerMeter = 220.0 * scale;

  return {LONG(centerX + pixelsPerMeter * (p.x + 0.45 * p.z)),
          LONG(groundY - pixelsPerMeter * (p.y + 0.22 * p.z))};
}

void Window::DrawStone(HDC dc) const {
  const Stone& stone = cube_.stone;
  POINT center = Project(stone.pos);
  int rx = Project(stone.pos + Vec{stone.radius.x, 0, 0}).x - center.x;
  int ry = center.y - Project(stone.pos + Vec{0, stone.radius.y, 0}).y;

  for (int i = 32; i > 0; --i) {
    int x = center.x - rx * (32 - i) / 96;
    int y = center.y - ry * (32 - i) / 80;
    COLORREF color = RGB(221 - 5*i, 200 - 4*i, 169 - 3*i);
    SetDCBrushColor(dc, color);
    SetDCPenColor(dc, color);
    Ellipse(dc, x - rx*i/32, y - ry*i/32, x + rx*i/32, y + ry*i/32);
  }
}

void Window::Draw(HDC dc) const {
  RECT area{};
  GetClientRect(handle_, &area);

  FillRect(dc, &area, (HBRUSH)GetStockObject(BLACK_BRUSH));
  SelectObject(dc, GetStockObject(DC_PEN));
  SelectObject(dc, GetStockObject(DC_BRUSH));
  SetDCPenColor(dc, RGB(63, 80, 85));
  SetDCBrushColor(dc, RGB(22, 32, 36));
  constexpr double w = Cube::halfWidth, d = Cube::halfDepth;
  POINT floor[] = {Project({-w, 0, -d}), Project({w, 0, -d}),
                   Project({w, 0, d}), Project({-w, 0, d})};
  Polygon(dc, floor, 4);

  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, RGB(235, 245, 240));
  const wchar_t* keys = L"Q — камень    E — падение    W — покой    F — очистить    Пробел — пауза";
  TextOutW(dc, 20, 15, keys, lstrlenW(keys));
  const wchar_t* hint = cube_.paused ? L"Пауза" : (cube_.pressing ? L"Сжатие" : L"Зажмите ЛКМ на кубе, чтобы сжать его");
  TextOutW(dc, 20, 38, hint, lstrlenW(hint));
  if (!cube_.active) return;

  for (int pass = 0; pass < 2; ++pass) {
    if (pass == 1 && cube_.stone.active) DrawStone(dc);
    bool front = pass == 1;
    SetDCBrushColor(dc, front ? RGB(148,255,194) : RGB(65,180,132));
    SetDCPenColor(dc, front ? RGB(78,205,147) : RGB(33,109,82));

    for (const Spring& s : cube_.springs) {
      if (s.rest > Cube::spacing + 1e-6) continue;
      bool nearFace = (s.a / 4) % 4 == 0 && (s.b / 4) % 4 == 0;
      if (nearFace != front) continue;

      double part = std::clamp(4 * cube_.wrap - s.a / 16, 0.0, 1.0);
      if (part == 0) continue;
      Vec a = cube_.points[s.a].pos;
      Vec b = cube_.points[s.b].pos;
      POINT start = Project(a), end = Project(a + (b - a) * part);
      MoveToEx(dc, start.x, start.y, nullptr);
      LineTo(dc, end.x, end.y);
    }
    for (int i = 0; i < Cube::count; ++i) {
      if (((i / 4) % 4 == 0) != front || 4 * cube_.wrap <= i / 16) continue;
      POINT p = Project(cube_.points[i].pos);
      int r = front ? 4 : 3;
      Ellipse(dc, p.x - r, p.y - r, p.x + r, p.y + r);
    }
  }
}

bool Window::HitCube(int x, int y) const {
  if (cube_.springs.empty() || cube_.paused) return false;
  RECT box{width_, height_, 0, 0};
  for (int i = 0; i < Cube::count; ++i) {
    if (4 * cube_.wrap <= i / 16) continue;
    POINT p = Project(cube_.points[i].pos);
    box.left = (std::min)(box.left, p.x - 4);
    box.right = (std::max)(box.right, p.x + 5);
    box.top = (std::min)(box.top, p.y - 4);
    box.bottom = (std::max)(box.bottom, p.y + 5);
  }
  return PtInRect(&box, POINT{x, y}) != 0;
}

void Window::StopPress() {
  cube_.pressing = false;
  if (GetCapture() == handle_) ReleaseCapture();
}

void Window::OnKeyDown(WPARAM key) {
  if (key == 'Q' || key == 'W' || key == 'E' || key == 'F' || key == VK_SPACE)
    StopPress();
  switch (key) {
    case 'W':
      cube_.spawnAtRest();
      break;
    case 'Q':
      cube_.launch();
      break;
    case 'E':
      cube_.spawn();
      break;
    case 'F':
      cube_.clear();
      break;
    case VK_SPACE:
      if (cube_.active) cube_.paused = !cube_.paused;
      break;
  }
}

LRESULT CALLBACK Window::WindowProc(HWND hwnd, UINT msg, WPARAM key,
                                    LPARAM data) {
  if (msg == WM_NCCREATE) {
    auto* creation = reinterpret_cast<CREATESTRUCTW*>(data);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA,
                      reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
  }
  auto* window =
      reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  if (!window) return DefWindowProcW(hwnd, msg, key, data);

  switch (msg) {
    case WM_LBUTTONDOWN:
      if (window->HitCube(GET_X_LPARAM(data), GET_Y_LPARAM(data))) {
        window->cube_.pressing = true;
        SetCapture(hwnd);
      }
      return 0;
    case WM_LBUTTONUP:
    case WM_CANCELMODE:
    case WM_KILLFOCUS:
      window->StopPress();
      break;
    case WM_CAPTURECHANGED:
      window->cube_.pressing = false;
      break;
  }

  if (msg == WM_SIZE) {
    window->width_ = LOWORD(data);
    window->height_ = HIWORD(data);

    return 0;
  }

  if (msg == WM_DESTROY) {
    PostQuitMessage(0);
    return 0;
  }

  if (msg == WM_KEYDOWN && !(data & (1L << 30))) {
    window->OnKeyDown(key);
  }

  if (msg == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    HDC buffer = CreateCompatibleDC(dc);
    RECT area{};
    GetClientRect(hwnd, &area);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, area.right, area.bottom);
    HGDIOBJ old = SelectObject(buffer, bitmap);
    window->Draw(buffer);
    BitBlt(dc, 0, 0, area.right, area.bottom, buffer, 0, 0, SRCCOPY);
    SelectObject(buffer, old);
    DeleteObject(bitmap);
    DeleteDC(buffer);
    EndPaint(hwnd, &ps);
    return 0;
  }

  return DefWindowProcW(hwnd, msg, key, data);
}
