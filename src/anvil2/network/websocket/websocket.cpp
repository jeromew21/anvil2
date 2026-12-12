#include "websocket.h"

#include "cacert.h" // generated file

#include <atomic>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#if defined(__EMSCRIPTEN__) || defined(ANVIL2_USE_EMSCRIPTEN_WS)
#include <emscripten/websocket.h>
#else
#include <ixwebsocket/IXWebSocket.h>
#if defined(_WIN32)
#include <ixwebsocket/IXNetSystem.h>
#endif
#endif

namespace {
struct QueuedEvent {
    enum class Type { Open, Close, Error, Message };
    Type type;
    int code = 0;
    bool isBinary = false;
    std::string text;
    std::vector<uint8_t> binary;
};
} // namespace

struct WebSocket::Impl {
    std::atomic<State> currentState{State::Closed};
    OnOpenCallback onOpen;
    OnCloseCallback onClose;
    OnErrorCallback onError;
    OnMessageCallback onMessage;

    std::mutex queueMutex;
    std::vector<QueuedEvent> eventQueue;

    void pushEvent(QueuedEvent &&ev) {
        std::lock_guard<std::mutex> lock(queueMutex);
        eventQueue.push_back(std::move(ev));
    }

#if defined(__EMSCRIPTEN__) || defined(ANVIL2_USE_EMSCRIPTEN_WS)
    EMSCRIPTEN_WEBSOCKET_T socket = 0;

    static EM_BOOL handleOpen(int, const EmscriptenWebSocketOpenEvent *,
                              void *userData) {
        auto *self = static_cast<Impl *>(userData);
        self->currentState = State::Open;
        self->pushEvent({QueuedEvent::Type::Open});
        return EM_TRUE;
    }

    static EM_BOOL handleClose(int, const EmscriptenWebSocketCloseEvent *e,
                               void *userData) {
        auto *self = static_cast<Impl *>(userData);
        self->currentState = State::Closed;
        self->pushEvent({QueuedEvent::Type::Close, e->code, false,
                         e->reason ? e->reason : ""});
        return EM_TRUE;
    }

    static EM_BOOL handleError(int, const EmscriptenWebSocketErrorEvent *,
                               void *userData) {
        auto *self = static_cast<Impl *>(userData);
        self->pushEvent(
            {QueuedEvent::Type::Error, 0, false, "WebSocket error"});
        return EM_TRUE;
    }

    static EM_BOOL handleMessage(int, const EmscriptenWebSocketMessageEvent *e,
                                 void *userData) {
        auto *self = static_cast<Impl *>(userData);
        QueuedEvent ev{QueuedEvent::Type::Message};
        ev.isBinary = !e->isText;
        if (e->data && e->numBytes > 0) {
            // Emscripten null-terminates text frames; exclude the trailing '\0'
            size_t len = e->isText ? (e->numBytes - 1) : e->numBytes;
            ev.binary.assign(e->data, e->data + len);
        }
        self->pushEvent(std::move(ev));
        return EM_TRUE;
    }

    ~Impl() {
        if (socket > 0) {
            emscripten_websocket_close(socket, 1000, "Destroyed");
            emscripten_websocket_delete(socket);
        }
    }
#else
    ix::WebSocket ws;

    Impl() {
#if defined(_WIN32)
        // Required once per process on Windows to initialize WinSock2
        static bool netInitialized = []() { return ix::initNetSystem(); }();
        (void)netInitialized;
#endif
        // Disable automatic reconnect by default so game state stays
        // predictable
        ws.disableAutomaticReconnection();

        ws.setOnMessageCallback([this](const ix::WebSocketMessagePtr &msg) {
            switch (msg->type) {
            case ix::WebSocketMessageType::Open:
                currentState = State::Open;
                pushEvent({QueuedEvent::Type::Open});
                break;

            case ix::WebSocketMessageType::Close:
                currentState = State::Closed;
                pushEvent({QueuedEvent::Type::Close, msg->closeInfo.code, false,
                           msg->closeInfo.reason});
                break;

            case ix::WebSocketMessageType::Error:
                pushEvent({QueuedEvent::Type::Error, 0, false,
                           msg->errorInfo.reason});
                break;

            case ix::WebSocketMessageType::Message: {
                QueuedEvent ev{QueuedEvent::Type::Message};
                ev.isBinary = msg->binary;
                ev.binary.assign(msg->str.begin(), msg->str.end());
                pushEvent(std::move(ev));
                break;
            }

            default:
                break;
            }
        });
    }

    ~Impl() { ws.stop(); }
#endif
};

WebSocket::WebSocket() : m_impl(std::make_unique<Impl>()) {}
WebSocket::~WebSocket() = default;
WebSocket::WebSocket(WebSocket &&) noexcept = default;
WebSocket &WebSocket::operator=(WebSocket &&) noexcept = default;

void WebSocket::connect(std::string_view url) {
    close();
    m_impl->currentState = State::Connecting;

#if defined(__EMSCRIPTEN__) || defined(ANVIL2_USE_EMSCRIPTEN_WS)
    if (!emscripten_websocket_is_supported()) {
        m_impl->currentState = State::Closed;
        m_impl->pushEvent({QueuedEvent::Type::Error, 0, false,
                           "WebSockets not supported in browser"});
        return;
    }

    std::string urlStr(url);
    EmscriptenWebSocketCreateAttributes attr{urlStr.c_str(), nullptr, EM_TRUE};
    m_impl->socket = emscripten_websocket_new(&attr);

    if (m_impl->socket <= 0) {
        m_impl->currentState = State::Closed;
        m_impl->pushEvent(
            {QueuedEvent::Type::Error, 0, false, "Failed to create WebSocket"});
        return;
    }

    emscripten_websocket_set_onopen_callback(m_impl->socket, m_impl.get(),
                                             Impl::handleOpen);
    emscripten_websocket_set_onclose_callback(m_impl->socket, m_impl.get(),
                                              Impl::handleClose);
    emscripten_websocket_set_onerror_callback(m_impl->socket, m_impl.get(),
                                              Impl::handleError);
    emscripten_websocket_set_onmessage_callback(m_impl->socket, m_impl.get(),
                                                Impl::handleMessage);
#else
    ix::SocketTLSOptions tlsOptions;
    tlsOptions.caFile = get_ca_certs_();
    m_impl->ws.setTLSOptions(tlsOptions);

    m_impl->ws.setUrl(std::string(url));
    m_impl->ws.start();
#endif
}

void WebSocket::close(int code, std::string_view reason) {
    if (m_impl->currentState == State::Closed)
        return;
    m_impl->currentState = State::Closing;

#if defined(__EMSCRIPTEN__) || defined(ANVIL2_USE_EMSCRIPTEN_WS)
    if (m_impl->socket > 0) {
        std::string reasonStr(reason);
        emscripten_websocket_close(m_impl->socket,
                                   static_cast<unsigned short>(code),
                                   reasonStr.c_str());
        emscripten_websocket_delete(m_impl->socket);
        m_impl->socket = 0;
    }
    m_impl->currentState = State::Closed;
#else
    m_impl->ws.close(static_cast<uint16_t>(code), std::string(reason));
#endif
}

bool WebSocket::send_text(std::string_view text) {
    if (!is_open())
        return false;

#if defined(__EMSCRIPTEN__) || defined(ANVIL2_USE_EMSCRIPTEN_WS)
    std::string str(text);
    return emscripten_websocket_send_utf8_text(m_impl->socket, str.c_str()) ==
           EMSCRIPTEN_RESULT_SUCCESS;
#else
    return m_impl->ws.sendUtf8Text(std::string(text)).success;
#endif
}

bool WebSocket::send_binary(std::span<const uint8_t> data) {
    if (!is_open())
        return false;

#if defined(__EMSCRIPTEN__) || defined(ANVIL2_USE_EMSCRIPTEN_WS)
    return emscripten_websocket_send_binary(
               m_impl->socket, const_cast<uint8_t *>(data.data()),
               static_cast<uint32_t>(data.size())) == EMSCRIPTEN_RESULT_SUCCESS;
#else
    ix::IXWebSocketSendData sendData(
        reinterpret_cast<const char *>(data.data()), data.size());
    return m_impl->ws.sendBinary(sendData).success;
#endif
}

void WebSocket::poll() {
    std::vector<QueuedEvent> localQueue;
    {
        std::lock_guard<std::mutex> lock(m_impl->queueMutex);
        localQueue.swap(m_impl->eventQueue);
    }

    for (const auto &ev : localQueue) {
        switch (ev.type) {
        case QueuedEvent::Type::Open:
            if (m_impl->onOpen)
                m_impl->onOpen();
            break;
        case QueuedEvent::Type::Close:
            if (m_impl->onClose)
                m_impl->onClose(ev.code, ev.text);
            break;
        case QueuedEvent::Type::Error:
            if (m_impl->onError)
                m_impl->onError(ev.text);
            break;
        case QueuedEvent::Type::Message:
            if (m_impl->onMessage)
                m_impl->onMessage(ev.binary, ev.isBinary);
            break;
        }
    }
}

WebSocket::State WebSocket::state() const {
    return m_impl->currentState.load();
}
void WebSocket::on_open(OnOpenCallback cb) { m_impl->onOpen = std::move(cb); }
void WebSocket::on_close(OnCloseCallback cb) {
    m_impl->onClose = std::move(cb);
}
void WebSocket::on_error(OnErrorCallback cb) {
    m_impl->onError = std::move(cb);
}
void WebSocket::on_message(OnMessageCallback cb) {
    m_impl->onMessage = std::move(cb);
}
