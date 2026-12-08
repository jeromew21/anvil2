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

bool emit_one(ParticleEmitter &e) {
    for (auto &p : e.pool) {
        if (!p.active) {
            spawn_particle(e, p);
            return true;
        }
    }
    return false;
}
} // namespace

void ParticleEmitter::restart() {
    if (static_cast<int>(pool.size()) != amount) {
        pool.assign(static_cast<size_t>(amount), Particle{});
    }
    emitting = true;
    emit_accum = 0.0f;
    cycle_timer = 0.0f;
    emitted_in_cycle = 0;
}

void ParticleEmitter::update(float dt) {
    if (static_cast<int>(pool.size()) != amount) {
        pool.resize(static_cast<size_t>(amount));
    }

    // 1. Update and free expired particles FIRST so slots are available this frame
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

    if (!emitting || amount <= 0 || lifetime <= 0.0f) return;

    // 2. Steady stream (explosiveness == 0)
    if (explosiveness <= 0.001f) {
        float rate = static_cast<float>(amount) / lifetime;
        emit_accum += rate * dt;

        while (emit_accum >= 1.0f) {
            if (!emit_one(*this)) {
                emit_accum = 1.0f; // Cap backlog until a slot frees up
                break;
            }
            emit_accum -= 1.0f;
            emitted_in_cycle++;

            if (one_shot && emitted_in_cycle >= amount) {
                emitting = false;
                break;
            }
        }
        return;
    }

    // 3. Burst / explosive mode (explosiveness > 0)
    cycle_timer += dt;

    if (explosiveness >= 0.999f) {
        if (emitted_in_cycle == 0) {
            for (int i = 0; i < amount; ++i) {
                if (!emit_one(*this)) break;
            }
            emitted_in_cycle = amount;
            if (one_shot) {
                emitting = false;
                return;
            }
        }
    } else if (emitted_in_cycle < amount) {
        float active_window = lifetime * (1.0f - explosiveness);
        float rate = static_cast<float>(amount) / active_window;
        emit_accum += rate * dt;

        while (emit_accum >= 1.0f && emitted_in_cycle < amount) {
            if (!emit_one(*this)) {
                emit_accum = 1.0f;
                break;
            }
            emit_accum -= 1.0f;
            emitted_in_cycle++;
        }

        if (one_shot && emitted_in_cycle >= amount) {
            emitting = false;
            return;
        }
    }

    // Reset for next periodic burst when looping
    if (!one_shot && cycle_timer >= lifetime) {
        cycle_timer = std::fmod(cycle_timer, lifetime);
        emitted_in_cycle = 0;
        emit_accum = 0.0f;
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
