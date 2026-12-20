#include <chrono>
#include <thread>

#include "Cube.h"
#include "Window.h"

int main() {
  Cube cube;
  Window window(cube);
  if (!window.Create(L"Желейный куб", 800, 640)) return 1;
  window.Show();

  constexpr double dt = 1.0 / 240;
  using Clock = std::chrono::steady_clock;
  auto last = Clock::now();
  double elapsed = 0;
  while (window.ProcessMessages()) {
    auto now = Clock::now();
    double frame = std::chrono::duration<double>(now - last).count();
    last = now;
    if (cube.active && !cube.paused)
      elapsed += (frame < 0.05 ? frame : 0.05);
    else
      elapsed = 0;
    while (elapsed >= dt) {
      cube.step(dt);
      elapsed -= dt;
    }
    window.Redraw();
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
}
