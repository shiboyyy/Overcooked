// =============================================================================
// NetSocket.cpp —— TCP 套接字封装的实现（Windows Winsock）
// =============================================================================

#include "NetSocket.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <fcntl.h>
#include <unistd.h>
#include <netdb.h>
#include <cstring>
#endif

#include <cstring>

namespace overcooked {
namespace net {
namespace {

#if defined(_WIN32)
using RawSocket = SOCKET;
constexpr RawSocket kInvalidSocket = INVALID_SOCKET;

void EnsureWinsock() {
    static bool started = []() {
        WSADATA data;
        return WSAStartup(MAKEWORD(2, 2), &data) == 0;
    }();
    (void)started;
}

bool SetNonBlocking(RawSocket s) {
    u_long one = 1;
    return ioctlsocket(s, FIONBIO, &one) == 0;
}

bool WouldBlock() {
    const int err = WSAGetLastError();
    return err == WSAEWOULDBLOCK || err == WSAEINPROGRESS;
}
#else
using RawSocket = int;
constexpr RawSocket kInvalidSocket = -1;

void EnsureWinsock() {}

bool SetNonBlocking(RawSocket s) {
    const int flags = fcntl(s, F_GETFL, 0);
    return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
}

bool WouldBlock() {
    return errno == EWOULDBLOCK || errno == EAGAIN || errno == EINPROGRESS;
}
#endif

}  // namespace

// -----------------------------------------------------------------------------
// 本机 IPv4 地址（给房主看）
// -----------------------------------------------------------------------------
std::string LocalIPv4Addresses() {
    EnsureWinsock();
    std::string result;
#if defined(_WIN32)
    char host[256] = {0};
    if (gethostname(host, sizeof(host) - 1) != 0) {
        return "127.0.0.1";
    }
    addrinfo hints;
    std::memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    addrinfo* list = nullptr;
    if (getaddrinfo(host, nullptr, &hints, &list) != 0 || list == nullptr) {
        return "127.0.0.1";
    }
    for (addrinfo* it = list; it != nullptr; it = it->ai_next) {
        char ip[64] = {0};
        const auto* addr = reinterpret_cast<sockaddr_in*>(it->ai_addr);
        if (inet_ntop(AF_INET, &addr->sin_addr, ip, sizeof(ip)) != nullptr) {
            if (!result.empty()) result += ", ";
            result += ip;
        }
    }
    freeaddrinfo(list);
    if (result.empty()) {
        result = "127.0.0.1";
    }
#endif
    return result.empty() ? "127.0.0.1" : result;
}

// -----------------------------------------------------------------------------
// TcpSocket
// -----------------------------------------------------------------------------
TcpSocket::TcpSocket() {
    EnsureWinsock();
}

TcpSocket::~TcpSocket() {
    Close();
}

bool TcpSocket::IsOpen() const {
    return handle_ != static_cast<std::uintptr_t>(~0) &&
           handle_ != static_cast<std::uintptr_t>(kInvalidSocket);
}

void TcpSocket::Close() {
    if (IsOpen()) {
        RawSocket s = static_cast<RawSocket>(handle_);
#if defined(_WIN32)
        closesocket(s);
#else
        close(s);
#endif
    }
    handle_ = static_cast<std::uintptr_t>(kInvalidSocket);
    inbox_.clear();
    outbox_.clear();
}

bool TcpSocket::Listen(unsigned short port) {
    Close();
    RawSocket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == kInvalidSocket) {
        return false;
    }
#if defined(_WIN32)
    // Windows 的 SO_REUSEADDR 允许"抢绑"别人已经占用的端口：绑定看似成功，
    // 但连接其实进不来。所以 Windows 上要求独占端口，被占用时直接失败。
    int exclusive = 1;
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
               reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
#else
    int reuse = 1;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse), sizeof(reuse));
#endif

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(port);

    if (bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
#if defined(_WIN32)
        closesocket(s);
#else
        close(s);
#endif
        return false;
    }
    if (listen(s, 4) != 0) {
#if defined(_WIN32)
        closesocket(s);
#else
        close(s);
#endif
        return false;
    }
    SetNonBlocking(s);
    handle_ = static_cast<std::uintptr_t>(s);
    return true;
}

bool TcpSocket::Accept(TcpSocket& out) {
    if (!IsOpen()) {
        return false;
    }
    RawSocket s = static_cast<RawSocket>(handle_);
    sockaddr_in peer;
    socklen_t len = sizeof(peer);
    RawSocket client = accept(s, reinterpret_cast<sockaddr*>(&peer), &len);
    if (client == kInvalidSocket) {
        return false;  // 没有新连接（或出错），下次再试
    }
    SetNonBlocking(client);
    out.Close();
    out.handle_ = static_cast<std::uintptr_t>(client);
    return true;
}

bool TcpSocket::Connect(const std::string& ip, unsigned short port, int timeoutMs) {
    Close();
    RawSocket s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == kInvalidSocket) {
        return false;
    }
    SetNonBlocking(s);

    sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1) {
#if defined(_WIN32)
        closesocket(s);
#else
        close(s);
#endif
        return false;
    }

    const int rc = connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if (rc != 0) {
        if (!WouldBlock()) {
#if defined(_WIN32)
            closesocket(s);
#else
            close(s);
#endif
            return false;
        }
        // 连接还在进行中：用 select 等它"可写"（表示连上了或失败了）
        fd_set writeSet;
        FD_ZERO(&writeSet);
        FD_SET(s, &writeSet);
        timeval tv;
        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;
        const int ready = select(static_cast<int>(s) + 1, nullptr, &writeSet, nullptr, &tv);
        if (ready <= 0) {
#if defined(_WIN32)
            closesocket(s);
#else
            close(s);
#endif
            return false;
        }
        int error = 0;
        socklen_t errorLen = sizeof(error);
        getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &errorLen);
        if (error != 0) {
#if defined(_WIN32)
            closesocket(s);
#else
            close(s);
#endif
            return false;
        }
    }
    handle_ = static_cast<std::uintptr_t>(s);
    return true;
}

void TcpSocket::Send(std::uint8_t type, const std::vector<std::uint8_t>& payload) {
    if (!IsOpen()) {
        return;
    }
    // 帧格式：[4 字节长度][1 字节类型][内容...]  长度 = 1 + 内容长度
    const std::uint32_t length = static_cast<std::uint32_t>(payload.size() + 1);
    outbox_.push_back(static_cast<std::uint8_t>((length >> 24) & 0xFF));
    outbox_.push_back(static_cast<std::uint8_t>((length >> 16) & 0xFF));
    outbox_.push_back(static_cast<std::uint8_t>((length >> 8) & 0xFF));
    outbox_.push_back(static_cast<std::uint8_t>(length & 0xFF));
    outbox_.push_back(type);
    outbox_.insert(outbox_.end(), payload.begin(), payload.end());
    Flush();
}

void TcpSocket::Flush() {
    if (!IsOpen() || outbox_.empty()) {
        return;
    }
    RawSocket s = static_cast<RawSocket>(handle_);
    while (!outbox_.empty()) {
        const int sent = send(s, reinterpret_cast<const char*>(outbox_.data()),
                              static_cast<int>(outbox_.size()), 0);
        if (sent > 0) {
            outbox_.erase(outbox_.begin(), outbox_.begin() + sent);
        } else if (sent < 0 && WouldBlock()) {
            break;  // 发送缓冲满了，下一帧再发
        } else {
            Close();  // 连接断了
            break;
        }
    }
}

bool TcpSocket::Poll(std::vector<Message>& out) {
    if (!IsOpen()) {
        return false;
    }
    Flush();
    RawSocket s = static_cast<RawSocket>(handle_);
    char buffer[4096];
    for (;;) {
        const int got = recv(s, buffer, sizeof(buffer), 0);
        if (got > 0) {
            inbox_.insert(inbox_.end(), buffer, buffer + got);
        } else if (got == 0) {
            return false;  // 对方正常关闭
        } else if (WouldBlock()) {
            break;  // 暂时没数据了
        } else {
            return false;  // 出错
        }
    }
    // 从接收缓冲里拆出一条条完整消息
    for (;;) {
        if (inbox_.size() < 5) {
            break;
        }
        const std::uint32_t length = (static_cast<std::uint32_t>(inbox_[0]) << 24) |
                                     (static_cast<std::uint32_t>(inbox_[1]) << 16) |
                                     (static_cast<std::uint32_t>(inbox_[2]) << 8) |
                                     static_cast<std::uint32_t>(inbox_[3]);
        if (length < 1 || length > 4 * 1024 * 1024) {
            return false;  // 长度不对，协议被破坏了
        }
        if (inbox_.size() < 4 + length) {
            break;  // 还没收全，等下一帧
        }
        Message message;
        message.type = inbox_[4];
        message.payload.assign(inbox_.begin() + 5, inbox_.begin() + 4 + length);
        out.push_back(std::move(message));
        inbox_.erase(inbox_.begin(), inbox_.begin() + 4 + length);
    }
    return true;
}

}  // namespace net
}  // namespace overcooked
