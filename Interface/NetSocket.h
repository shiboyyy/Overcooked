#pragma once
// =============================================================================
// NetSocket.h —— 极简的 TCP 套接字封装（Windows Winsock，非阻塞）
//
// 为什么不用阻塞式：游戏每帧都要刷新画面，不能因为对方没发数据就卡住。
// 所以：
//   · 连接、收发全部"能读多少读多少、能写多少写多少"，读不到就下一帧再试
//   · 一条消息前面加 4 字节长度，解决 TCP "粘包"问题（两条消息粘在一起）
//
// 非 Windows 平台提供空实现（联机功能只在 Windows 上验证过）。
// =============================================================================

#include <cstdint>
#include <string>
#include <vector>

namespace overcooked {
namespace net {

// 列出本机所有 IPv4 地址，用逗号隔开（给房主看：让朋友连这个地址）
std::string LocalIPv4Addresses();

class TcpSocket {
public:
    struct Message {
        std::uint8_t type = 0;
        std::vector<std::uint8_t> payload;
    };

    TcpSocket();
    ~TcpSocket();
    TcpSocket(const TcpSocket&) = delete;
    TcpSocket& operator=(const TcpSocket&) = delete;

    bool IsOpen() const;
    void Close();

    // 服务器：在 port 上开始监听。失败（端口被占用等）返回 false。
    bool Listen(unsigned short port);
    // 服务器：接受一个已经连进来的客户端。没有新连接返回 false（不等待）。
    bool Accept(TcpSocket& out);

    // 客户端：连接指定 IP 和端口，最多等 timeoutMs 毫秒。成功返回 true。
    bool Connect(const std::string& ip, unsigned short port, int timeoutMs = 3000);

    // 发送一条消息（类型 + 内容）。发不出去的部分先存着，下一帧自动补发。
    void Send(std::uint8_t type, const std::vector<std::uint8_t>& payload);

    // 把还没发出去的数据尽量发掉
    void Flush();

    // 读走所有已经到达的完整消息（不阻塞）。
    // 返回 false 表示连接已经断开或出错（这时应该关闭并重连/回菜单）。
    bool Poll(std::vector<Message>& out);

private:
    std::uintptr_t handle_ = static_cast<std::uintptr_t>(~0);  // 无效套接字
    std::vector<std::uint8_t> inbox_;
    std::vector<std::uint8_t> outbox_;
};

}  // namespace net
}  // namespace overcooked
