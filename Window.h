#pragma once

#include <windows.h>

struct Cube;
struct Vec;

class Window {
 public:
  explicit Window(Cube& cube) : cube_(cube) {}
  bool Create(const wchar_t* title, int width, int height);
  void Show() const;
  HWND GetHandle() const;

  bool ProcessMessages() const;
  void Redraw() const;

 private:
  Cube& cube_;
  void Draw(HDC dc) const;
  void DrawStone(HDC dc) const;
  bool HitCube(int x, int y) const;
  void StopPress();
  double Scale() const;
  void OnKeyDown(WPARAM key);
  HWND handle_ = nullptr;

  int width_ = 0;
  int height_ = 0;
  POINT Project(Vec p) const;

  static LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam,
                                     LPARAM lParam);
};
