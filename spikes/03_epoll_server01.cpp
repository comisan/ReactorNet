#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <iostream>
#include <vector>

int main() {
    // 1. 创建监听套接字
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd == -1) {
        perror("socket");
        return 1;
    }

    // 开启端口复用，避免重启时因 TIME_WAIT 报 Address already in use
    int opt = 1;
    if (setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(lfd);
        return 1;
    }

    // 2. 绑定本地 IP 和端口
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(10000);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(lfd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1) {
        perror("bind");
        close(lfd);
        return 1;
    }

    // 3. 设置监听
    if (listen(lfd, 128) == -1) {
        perror("listen");
        close(lfd);
        return 1;
    }

    // 4. 创建 epoll 实例（注意是 epoll_create1 才能传 EPOLL_CLOEXEC）
    int epfd = epoll_create1(EPOLL_CLOEXEC);
    if (epfd == -1) {
        perror("epoll_create1");
        close(lfd);
        return 1;
    }

    // 将监听套接字 lfd 注册到 epoll，关注可读事件（有新连接进来）
    epoll_event ev{};
    ev.events = EPOLLIN;
    ev.data.fd = lfd;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, lfd, &ev) == -1) {
        perror("epoll_ctl add lfd");
        close(epfd);
        close(lfd);
        return 1;
    }

    std::cout << "[Server] Epoll Echo Server listening on 0.0.0.0:10000 ...\n";

    epoll_event evs[1024];
    constexpr int kMaxEvents = static_cast<int>(sizeof(evs) / sizeof(evs[0]));
    std::vector<char> buff(1024);  // 提到循环外面复用，避免每次 recv 反复分配内存

    // 5. 事件循环（这就是未来 EventLoop::loop() 的雏形！）
    while (true) {
        int num = epoll_wait(epfd, evs, kMaxEvents, -1);
        if (num == -1) {
            if (errno == EINTR) {
                continue;  // 被信号中断，正常重试
            }
            perror("epoll_wait");
            break;
        }

        for (int i = 0; i < num; ++i) {
            int fd = evs[i].data.fd;

            if (fd == lfd) {
                // 情况 A：监听 fd 就绪 -> 接受新客户端连接
                sockaddr_in cliaddr{};
                socklen_t clilen = sizeof(cliaddr);
                int cfd = accept(lfd, reinterpret_cast<sockaddr*>(&cliaddr), &clilen);
                if (cfd == -1) {
                    perror("accept");
                    continue;
                }

                epoll_event client_ev{};
                client_ev.events = EPOLLIN;
                client_ev.data.fd = cfd;
                if (epoll_ctl(epfd, EPOLL_CTL_ADD, cfd, &client_ev) == -1) {
                    perror("epoll_ctl add cfd");
                    close(cfd);
                    continue;
                }

                char ip[INET_ADDRSTRLEN]{};
                inet_ntop(AF_INET, &cliaddr.sin_addr, ip, sizeof(ip));
                std::cout << "[Server] 新客户端连接: " << ip << ":" << ntohs(cliaddr.sin_port)
                          << " (fd=" << cfd << ")\n";
            } else {
                // 情况 B：通信 fd 就绪 -> 读取客户端数据并回显
                ssize_t len = recv(fd, buff.data(), buff.size() - 1, 0);
                if (len > 0) {
                    buff[len] = '\0';
                    std::cout << "[Recv fd=" << fd << "] " << buff.data();
                    ssize_t sent = send(fd, buff.data(), static_cast<size_t>(len), MSG_NOSIGNAL);
                    if (sent == -1) {
                        perror("send");
                        epoll_ctl(epfd, EPOLL_CTL_DEL, fd, nullptr);
                        close(fd);
                    }
                } else if (len == 0) {
                    // 客户端正常断开（不要 break，否则会跳过本轮其他就绪的客户端）
                    std::cout << "[Server] 客户端断开连接 (fd=" << fd << ")\n";
                    epoll_ctl(epfd, EPOLL_CTL_DEL, fd, nullptr);
                    close(fd);
                } else {
                    if (errno == EINTR) {
                        continue;
                    }
                    // 客户端异常断开（如 RST）：必须移除并关闭 fd，防止 LT 模式下死循环报错
                    perror("recv");
                    epoll_ctl(epfd, EPOLL_CTL_DEL, fd, nullptr);
                    close(fd);
                }
            }
        }
    }

    close(epfd);
    close(lfd);
    return 0;
}
