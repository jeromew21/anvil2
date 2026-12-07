#pragma once
#include <raylib.h>
#include <vector>

enum class EmissionShape { Point, Box, Circle };
enum class ParticleShape { Rect, Circle, Texture };

struct Particle {
    Vector2 pos{};
    Vector2 vel{};
    Vector2 size{8.0f, 8.0f};
    float rotation = 0.0f;
    float angular_vel = 0.0f;
    float age = 0.0f;
    float lifetime = 1.0f;
    Color color = WHITE;
    bool active = false;
};

struct ParticleEmitter {
    // --- Emission ---
    Vector2 position{};
    bool emitting = false;
    bool one_shot = true;
    float explosiveness = 1.0f; // 0.0 = steady stream, 1.0 = all at once
    int amount = 64;
    float lifetime = 2.0f;
    float lifetime_randomness = 0.25f;

    EmissionShape emission_shape = EmissionShape::Point;
    Vector2 emission_box_extents{0.0f, 0.0f};
    float emission_radius = 0.0f;

    // --- Kinematics ---
    Vector2 direction{0.0f, -1.0f};
    float spread = 45.0f; // Degrees (half-angle on each side)
    float velocity_min = 200.0f;
    float velocity_max = 450.0f;
    Vector2 gravity{0.0f, 500.0f};
    float damping = 1.5f;

    // --- Rotation & Appearance ---
    float angular_vel_min = -360.0f; // Degrees/sec
    float angular_vel_max = 360.0f;
    Vector2 size_min{6.0f, 10.0f};
    Vector2 size_max{10.0f, 16.0f};

    ParticleShape shape = ParticleShape::Rect;
    Texture2D texture{};
    Color palette[8] = {WHITE};
    int palette_count = 1;
    bool fade_out = true;

    // --- Runtime State ---
    std::vector<Particle> pool;
    float emit_accum = 0.0f;
    int emitted_in_cycle = 0;

    void restart();
    void update(float dt);
    void draw() const;
};

ParticleEmitter make_confetti_emitter(Vector2 pos);
