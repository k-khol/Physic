#include "Cube.h"

#include <algorithm>
#include <cmath>

constexpr double mass = 0.05, gravity = 9.81;
constexpr double dropHeight = 1.72;
constexpr double stiffness = 260, damping = 0.22;

static double dot(Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

static void confine(Vec& pos, Vec& vel, Vec radius = {}) {
  auto wall = [](double& x, double& v, double lo, double hi) {
    if (x < lo) {
      x = lo;
      v = std::max(0.0, v);
    }
    if (x > hi) {
      x = hi;
      v = std::min(0.0, v);
    }
  };
  double w = Cube::halfWidth - radius.x, d = Cube::halfDepth - radius.z;
  wall(pos.x, vel.x, -w, w);
  wall(pos.z, vel.z, -d, d);
  wall(pos.y, vel.y, radius.y, 2.32 - radius.y);
}

void Cube::clear() {
  pressing = false;
  pressForce = 0;
  stone = {};
  wrap = 0;
  active = false;
  paused = false;
  springs.clear();
}

void Cube::spawn() {
  clear();
  active = true;
  wrap = 1;
  buildGrid({0, dropHeight + 1.5 * spacing, 0}, {});
}

void Cube::spawnAtRest() {
  clear();
  active = true;
  wrap = 1;
  buildGrid({0, 1.5 * spacing, 0}, {});
  for (int i = 0; i < 240; ++i) {
    step(1.0 / 240);
    for (Particle& p : points) p.vel = p.vel * 0.86;
  }
  for (Particle& p : points) p.vel = {};
}

void Cube::launch() {
  clear();
  active = stone.active = true;
  stone.pos = {-2.04, 1.05, 0};
  stone.vel = {3.65, 4.15, 0};
}

void Cube::buildGrid(Vec center, Vec velocity) {
  int i = 0;
  for (int y = 0; y < 4; ++y)
    for (int z = 0; z < 4; ++z)
      for (int x = 0; x < 4; ++x)
        points[i++] = {
            center + Vec{x - 1.5, y - 1.5, z - 1.5} * spacing, velocity, {}};

  for (int a = 0; a < count; ++a)
    for (int b = a + 1; b < count; ++b) {
      Vec d = points[b].pos - points[a].pos;
      double length = std::sqrt(dot(d, d));
      if (length < 1.5 * spacing) springs.push_back({a, b, length});
    }
}

void Cube::stoneForces(double dt) {
  Vec center{}, velocity{};
  for (const Particle& p : points) {
    center = center + p.pos * (1.0 / count);
    velocity = velocity + p.vel * (1.0 / count);
  }
  Vec grip = (center - stone.pos) * 380 + (velocity - stone.vel) * 14;
  Vec force = grip + Vec{0, -stone.mass * gravity, 0};
  Vec r = stone.radius;
  for (Particle& p : points) {
    p.force = p.force - grip * (1.0 / count);

    Vec d = p.pos - stone.pos;
    Vec gradient{d.x / (r.x * r.x), d.y / (r.y * r.y), d.z / (r.z * r.z)};
    double q = dot(d, gradient);
    if (q >= 1 || q < 1e-12) continue;
    Vec n = gradient * (1.0 / std::sqrt(dot(gradient, gradient)));
    double depth = dot(d, n) * (1.0 / std::sqrt(q) - 1);
    double speed = dot(p.vel - stone.vel, n);
    Vec contact = n * std::max(0.0, 3200 * depth - 10 * speed);
    p.force = p.force + contact;
    force = force - contact;
  }
  stone.vel = stone.vel + force * (dt / stone.mass);
  stone.pos = stone.pos + stone.vel * dt;
  if (stone.pos.y < r.y) {
    stone.vel.x *= 0.92;
    stone.vel.z *= 0.92;
  }
  confine(stone.pos, stone.vel, r);
}

void Cube::step(double dt) {
  if (!active || paused) return;

  if (stone.active && springs.empty()) {
    stone.vel.y -= gravity * dt;
    stone.pos = stone.pos + stone.vel * dt;
    if (stone.pos.x < -0.36) return;

    stone.vel = stone.vel * (stone.mass / (stone.mass + count * mass));
    buildGrid(stone.pos, stone.vel);
  }

  // Сила тяжести
  for (Particle& p : points) p.force = {0, -mass * gravity, 0};

  // Считаем все силы до перемещения точек
  for (const Spring& s : springs) {
    Particle& a = points[s.a];
    Particle& b = points[s.b];
    Vec d = b.pos - a.pos;
    double length = std::sqrt(dot(d, d));
    if (length < 1e-9) continue;
    Vec n = d * (1.0 / length);
    double speed = dot(b.vel - a.vel, n);
    Vec f = n * (stiffness * (length - s.rest) + damping * speed);
    a.force = a.force + f;
    b.force = b.force - f;
  }

  if (stone.active) {
    wrap = std::min(1.0, wrap + dt / 0.24);
    stoneForces(dt);
  }

  constexpr double maxForce = 14.0;
  double change = maxForce * dt / 0.25;
  pressForce =
      std::clamp(pressForce + (pressing ? change : -change), 0.0, maxForce);
  for (int i = count - 16; i < count; ++i) points[i].force.y -= pressForce;

  // Полуявный Эйлер и контакт с полом
  for (Particle& p : points) {
    p.vel = p.vel + p.force * (dt / mass);
    p.pos = p.pos + p.vel * dt;
    if (p.pos.y < 0) {
      p.pos.y = 0;
      p.vel.x *= 0.85;
      p.vel.z *= 0.85;
      if (p.vel.y < 0) p.vel.y = 0;
    }
  }
  solveContacts();
}

void Cube::containStone() {
  Vec r = stone.radius;
  Vec& c = stone.pos;
  Vec& v = stone.vel;
  for (int i = 0; i < count; ++i) {
    Particle& p = points[i];
    auto limit = [&](int layer, double& x, double& speed, double center,
                     double radius, double& velocity) {
      if (layer != 0 && layer != 3) return;
      double sign = layer == 0 ? -1.0 : 1.0;
      if (sign * (x - center) >= radius) return;
      x = center + sign * radius;
      if (sign * (speed - velocity) < 0) {
        double impulse = (speed - velocity) / (1.0 / mass + 1.0 / stone.mass);
        speed -= impulse / mass;
        velocity += impulse / stone.mass;
      }
    };
    limit(i % 4, p.pos.x, p.vel.x, c.x, r.x, v.x);
    limit(i / 16, p.pos.y, p.vel.y, c.y, r.y, v.y);
    limit(i / 4 % 4, p.pos.z, p.vel.z, c.z, r.z, v.z);
  }
}

void Cube::solveContacts() {
  constexpr double diameter = 0.15;
  for (int pass = 0; pass < 3; ++pass) {
    for (int i = 0; i < count; ++i) {
      for (int j = i + 1; j < count; ++j) {
        Particle& a = points[i];
        Particle& b = points[j];
        Vec d = b.pos - a.pos;
        double d2 = dot(d, d);
        if (d2 >= diameter * diameter) continue;
        double length = std::sqrt(d2);
        Vec n = length > 1e-9 ? d * (1 / length) : Vec{1, 0, 0};
        Vec shift = n * (0.5 * (diameter - length));
        a.pos = a.pos - shift;
        b.pos = b.pos + shift;
        double speed = dot(b.vel - a.vel, n);
        if (speed < 0) {
          a.vel = a.vel + n * (speed * 0.5);
          b.vel = b.vel - n * (speed * 0.5);
        }
      }
    }
    if (stone.active) {
      containStone();
      if (stone.pos.y <= stone.radius.y && stone.vel.y < 0) stone.vel.y = 0;
    }
    for (Particle& p : points) confine(p.pos, p.vel);
  }
}
