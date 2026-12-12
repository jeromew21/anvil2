#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string_view>

class WebSocket {
  public:
    enum class State { Closed, Connecting, Open, Closing };

    using OnOpenCallback = std::function<void()>;
    using OnCloseCallback =
        std::function<void(int code, std::string_view reason)>;
    using OnErrorCallback = std::function<void(std::string_view error)>;
    using OnMessageCallback =
        std::function<void(std::span<const uint8_t> data, bool isBinary)>;

    WebSocket();
    ~WebSocket();

    WebSocket(const WebSocket &) = delete;
    WebSocket &operator=(const WebSocket &) = delete;
    WebSocket(WebSocket &&) noexcept;
    WebSocket &operator=(WebSocket &&) noexcept;

    void connect(std::string_view url);
    void close(int code = 1000, std::string_view reason = "");

    bool send_text(std::string_view text);
    bool send_binary(std::span<const uint8_t> data);

    // Call once per frame on your main/game thread to dispatch queued events
    // safely
    void poll();

    State state() const;
    bool is_open() const { return state() == State::Open; }

    void on_open(OnOpenCallback cb);
    void on_close(OnCloseCallback cb);
    void on_error(OnErrorCallback cb);
    void on_message(OnMessageCallback cb);

  private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
