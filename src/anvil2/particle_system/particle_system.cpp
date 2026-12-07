#include "particle_system.h"
#include <cmath>

namespace {
float randf(float lo, float hi) {
    return lo + (hi - lo) * (static_cast<float>(GetRandomValue(0, 10000)) / 10000.0f);
}

void spawn_particle(const ParticleEmitter &e, Particle &p) {
    p.active = true;
    p.age = 0.0f;
    p.lifetime = e.lifetime * (1.0f - randf(0.0f, e.lifetime_randomness));
    if (p.lifetime < 0.05f) p.lifetime = 0.05f;

    p.pos = e.position;
    if (e.emission_shape == EmissionShape::Box) {
        p.pos.x += randf(-e.emission_box_extents.x, e.emission_box_extents.x);
        p.pos.y += randf(-e.emission_box_extents.y, e.emission_box_extents.y);
    } else if (e.emission_shape == EmissionShape::Circle) {
        float a = randf(0.0f, 2.0f * PI);
        float r = std::sqrt(randf(0.0f, 1.0f)) * e.emission_radius;
        p.pos.x += std::cos(a) * r;
        p.pos.y += std::sin(a) * r;
    }

    float base_angle = std::atan2(e.direction.y, e.direction.x);
    float angle = base_angle + randf(-e.spread, e.spread) * DEG2RAD;
    float speed = randf(e.velocity_min, e.velocity_max);
    p.vel = {std::cos(angle) * speed, std::sin(angle) * speed};

    p.rotation = randf(0.0f, 360.0f);
    p.angular_vel = randf(e.angular_vel_min, e.angular_vel_max);
    p.size = {randf(e.size_min.x, e.size_max.x), randf(e.size_min.y, e.size_max.y)};

    int idx = (e.palette_count > 1) ? GetRandomValue(0, e.palette_count - 1) : 0;
    p.color = e.palette[idx];
}

void emit_one(ParticleEmitter &e) {
    for (auto &p : e.pool) {
        if (!p.active) {
            spawn_particle(e, p);
            return;
        }
    }
}
} // namespace

void ParticleEmitter::restart() {
    if (static_cast<int>(pool.size()) != amount) {
        pool.assign(static_cast<size_t>(amount), Particle{});
    }
    emitting = true;
    emit_accum = 0.0f;
    emitted_in_cycle = 0;

    if (explosiveness >= 0.999f) {
        for (int i = 0; i < amount; ++i) {
            emit_one(*this);
        }
        emitted_in_cycle = amount;
        if (one_shot) emitting = false;
    }
}

void ParticleEmitter::update(float dt) {
    if (static_cast<int>(pool.size()) != amount) {
        pool.resize(static_cast<size_t>(amount));
    }

    if (emitting && explosiveness < 0.999f) {
        float active_window = lifetime * (1.0f - explosiveness);
        float rate = (active_window > 0.001f) ? (static_cast<float>(amount) / active_window) : 1e6f;
        emit_accum += rate * dt;

        while (emit_accum >= 1.0f) {
            emit_one(*this);
            emit_accum -= 1.0f;
            emitted_in_cycle++;

            if (one_shot && emitted_in_cycle >= amount) {
                emitting = false;
                break;
            }
        }
    }

    float drag = std::exp(-damping * dt);
    for (auto &p : pool) {
        if (!p.active) continue;

        p.age += dt;
        if (p.age >= p.lifetime) {
            p.active = false;
            continue;
        }

        p.vel.x = (p.vel.x + gravity.x * dt) * drag;
        p.vel.y = (p.vel.y + gravity.y * dt) * drag;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.rotation += p.angular_vel * dt;
    }
}

void ParticleEmitter::draw() const {
    for (const auto &p : pool) {
        if (!p.active) continue;

        Color c = p.color;
        if (fade_out) {
            float t = p.age / p.lifetime;
            if (t > 0.7f) {
                float alpha = 1.0f - (t - 0.7f) / 0.3f;
                c.a = static_cast<unsigned char>(c.a * alpha);
            }
        }

        if (shape == ParticleShape::Rect) {
            Rectangle r{p.pos.x, p.pos.y, p.size.x, p.size.y};
            DrawRectanglePro(r, {p.size.x * 0.5f, p.size.y * 0.5f}, p.rotation, c);
        } else if (shape == ParticleShape::Circle) {
            DrawCircleV(p.pos, p.size.x * 0.5f, c);
        } else if (shape == ParticleShape::Texture && texture.id > 0) {
            Rectangle src{0, 0, (float)texture.width, (float)texture.height};
            Rectangle dst{p.pos.x, p.pos.y, p.size.x, p.size.y};
            DrawTexturePro(texture, src, dst, {p.size.x * 0.5f, p.size.y * 0.5f}, p.rotation, c);
        }
    }
}

ParticleEmitter make_confetti_emitter(Vector2 pos) {
    ParticleEmitter e{
        .position = pos,
        .one_shot = true,
        .explosiveness = 0.9f,
        .amount = 120,
        .lifetime = 2.8f,
        .lifetime_randomness = 0.35f,
        .direction = {0.0f, -1.0f},
        .spread = 55.0f,
        .velocity_min = 250.0f,
        .velocity_max = 650.0f,
        .gravity = {0.0f, 480.0f},
        .damping = 1.8f,
        .angular_vel_min = -420.0f,
        .angular_vel_max = 420.0f,
        .size_min = {5.0f, 9.0f},
        .size_max = {8.0f, 15.0f},
        .shape = ParticleShape::Rect,
        .palette = {
            {244, 67, 54, 255},
            {255, 193, 7, 255},
            {76, 175, 80, 255},
            {33, 150, 243, 255},
            {156, 39, 176, 255},
            {255, 112, 67, 255},
        },
        .palette_count = 6,
    };
    return e;
}
