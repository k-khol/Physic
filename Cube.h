#pragma once
#include <vector>

struct Vec {
  double x, y, z;
  Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
  Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
  Vec operator*(double s) const { return {x * s, y * s, z * s}; }
};
struct Particle {
  Vec pos, vel, force;
};
struct Spring {
  int a, b;
  double rest;
};
struct Stone {
  Vec pos{}, vel{};
  Vec radius{0.21, 0.14, 0.15};
  double mass = 0.65;
  bool active = false;
};

struct Cube {
  Stone stone;
  double wrap = 0;
  void launch();
  void buildGrid(Vec center, Vec velocity);
  void stoneForces(double dt);

  static constexpr double halfWidth = 1.39, halfDepth = 0.8;
  static constexpr int count = 64;
  static constexpr double spacing = 0.18;
  Particle points[count]{};
  std::vector<Spring> springs;
  bool active = false, paused = false;

  bool pressing = false;
  double pressForce = 0;
  void spawnAtRest();
  void solveContacts();
  void containStone();
  void spawn();
  void clear();
  void step(double dt);
};
