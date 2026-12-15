/**
 * Main example using Raylib, ImGui, and anvil2 utilities
 * Demonstrates:
 * - Raylib window creation
 * - ImGui integration
 * - Lua integration
 * - anvil2 utilities (signal, defer, random)
 * - WebSocket connection with anvil2_net
 */
#include "anvil2/defer/defer.hpp"
#include "anvil2/network/websocket/websocket.h"
#include "anvil2/particle_system/particle_system.h"
#include "anvil2/random/random.hpp"
#include "anvil2/signal/signal.hpp"

#include <ankerl/unordered_dense.h>
#include <moodycamel/concurrentqueue.h>
#include <spdlog/spdlog.h>

#include <imgui.h>
#include <raylib.h>
#include <rlImGui.h> // include the API header

#include <fmt/core.h>

#include <sol/sol.hpp>

WebSocket ws;

void initNetwork() {
    ws.on_open([]() {
        spdlog::info("WebSocket connected.");
        ws.send_text(R"({"type":"join"})");
    });

    ws.on_message([](std::span<const uint8_t> data, bool isBinary) {
        if (!isBinary) {
            std::string_view text(reinterpret_cast<const char *>(data.data()),
                                  data.size());
            std::cout << "Received: " << text << "\n";
        }
    });

    // ws.connect("wss://echo.websocket.events");
    ws.connect("wss://ws.postman-echo.com/raw");
}

ParticleEmitter make_confetti_emitter(Vector2 pos) {
    ParticleEmitter e{
        .position = pos,
        .one_shot = false,
        .explosiveness = 0.f,
        .amount = 2000,
        .lifetime = 12.8f,
        .lifetime_randomness = 0.10f,
        .direction = {0.0f, -1.0f},
        .spread = 67.0f,
        .velocity_min = 850.0f,
        .velocity_max = 1150.0f,
        .gravity = {0.0f, 480.0f},
        .damping = 1.8f,
        .angular_vel_min = -420.0f,
        .angular_vel_max = 420.0f,
        .size_min = {5.0f, 9.0f},
        .size_max = {8.0f, 15.0f},
        .shape = ParticleShape::Rect,
        .palette =
            {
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

int main(int argc, char *argv[]) {
    fmt::println("Hello, World!");
    moodycamel::ConcurrentQueue<int> q;
    q.enqueue(25);

    rnd::seed(0);

    Signal<> signal;

    SetTraceLogLevel(LOG_NONE);

    Defer defer([&] {
        fmt::println("Deferred execution");

        for (int i = 0; i < 10; ++i) {
            fmt::println("Random number {}: {}", i,
                         rnd::random_integer(0, 100));
        }

        signal.emit();
    });

    sol::state lua;
    int x = 0;
    lua.set_function("beep", [&x] {
        ++x;
        fmt::println("fooo {}", rnd::random());
    });
    lua.script("beep()");
    assert(x == 1);

    int item;
    bool found = q.try_dequeue(item);
    assert(found && item == 25);

    int id = 0;

    const int screenWidth = 800;
    const int screenHeight = 450;

    signal.connect([] { fmt::println("Signal triggered"); });
    signal.connect([] {
        fmt::println("Signal triggered (2)");
        spdlog::info("it did get triggered!");
    });

    signal.emit();
    auto confetti = make_confetti_emitter({640.0f, 700.0f});

    initNetwork();

    InitWindow(screenWidth, screenHeight,
               "raylib [core] example - basic window");

    SetTargetFPS(60); // Set our game to run at 60 frames-per-second
    //--------------------------------------------------------------------------------------

    rlImGuiSetup(
        true); // sets up ImGui with ether a dark or light default theme
    // Main game loop
    while (!WindowShouldClose()) // Detect window close button or ESC key
    {
        // Update
        //----------------------------------------------------------------------------------
        // TODO: Update your variables here
        //----------------------------------------------------------------------------------
        ws.poll();

        // Draw
        //----------------------------------------------------------------------------------
        BeginDrawing();
        rlImGuiBegin(); // starts the ImGui content mode. Make all ImGui calls
                        // after this
        {
            ImGui::Begin("hello");
            ImGui::End();
            ClearBackground(RAYWHITE);
            DrawText("Congrats! You created your first window!", 190, 200, 20,
                     LIGHTGRAY);

            if (IsKeyPressed(KEY_SPACE)) {
                confetti.position = {GetScreenWidth() * 0.5f,
                                     GetScreenHeight() * 0.85f};
                confetti.restart();
            }

            confetti.update(GetFrameTime());
            confetti.draw();
        }
        rlImGuiEnd(); // ends the ImGui content mode. Make all ImGui calls
                      // before this
        EndDrawing();
        //----------------------------------------------------------------------------------
    }

    rlImGuiShutdown(); // cleans up ImGui
    // De-Initialization
    //--------------------------------------------------------------------------------------
    CloseWindow(); // Close window and OpenGL context
    //--------------------------------------------------------------------------------------

    return 0;
}
