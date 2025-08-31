#include <iostream>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>

#include <unistd.h>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static const int PORT = 8080;
static const int BUFFER_SIZE = 1024000;   // 1000KB
static const int MAX_EVENTS = 1024;

// 设置 fd 为非阻塞
int set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        perror("fcntl(F_GETFL)");
        return -1;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        perror("fcntl(F_SETFL O_NONBLOCK)");
        return -1;
    }
    return 0;
}

// 设置 FD_CLOEXEC
int set_cloexec(int fd) {
    int flags = fcntl(fd, F_GETFD);
    if (flags == -1) {
        perror("fcntl(F_GETFD)");
        return -1;
    }
    if (fcntl(fd, F_SETFD, flags | FD_CLOEXEC) == -1) {
        perror("fcntl(F_SETFD FD_CLOEXEC)");
        return -1;
    }
    return 0;
}

// epoll 辅助
bool epoll_add(int epfd, int fd, uint32_t events) {
    epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    if (epoll_ctl(epfd, EPOLL_CTL_ADD, fd, &ev) == -1) {
        perror("epoll_ctl ADD");
        return false;
    }
    return true;
}
bool epoll_mod(int epfd, int fd, uint32_t events) {
    epoll_event ev{};
    ev.events = events;
    ev.data.fd = fd;
    if (epoll_ctl(epfd, EPOLL_CTL_MOD, fd, &ev) == -1) {
        perror("epoll_ctl MOD");
        return false;
    }
    return true;
}
void epoll_del_and_close(int epfd, int fd,
                         std::unordered_map<int, std::string>& outbuf,
                         std::unordered_set<int>& close_after_send,
                         std::unordered_map<int, std::string>& client_ips) {
    epoll_ctl(epfd, EPOLL_CTL_DEL, fd, nullptr);
    close(fd);
    outbuf.erase(fd);
    close_after_send.erase(fd);
    client_ips.erase(fd);
    std::cout << "关闭客户端连接: fd=" << fd << std::endl;
}

// 去除行尾 \r\n
static inline void rtrim_crlf(std::string& s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) {
        s.pop_back();
    }
}

int main() {
    // 1) 创建 server socket（非阻塞 + close-on-exec）
    int server_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (server_fd == -1) {
        perror("socket 创建失败");
        return EXIT_FAILURE;
    }

    // 2) setsockopt：不可按位或，分开设置
    int on = 1;
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on)) == -1) {
        perror("setsockopt SO_REUSEADDR 失败");
        return EXIT_FAILURE;
    }
#ifdef SO_REUSEPORT
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEPORT, &on, sizeof(on)) == -1) {
        // 非致命，可按需退出或忽略
        perror("setsockopt SO_REUSEPORT 失败");
    }
#endif

    // 3) 绑定地址
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(PORT);

    if (bind(server_fd, (sockaddr*)&address, sizeof(address)) == -1) {
        perror("bind 失败");
        return EXIT_FAILURE;
    }

    // 4) 监听
    if (listen(server_fd, SOMAXCONN) == -1) {
        perror("listen 失败");
        return EXIT_FAILURE;
    }

    // 5) epoll
    int epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    if (epoll_fd == -1) {
        perror("epoll_create1 失败");
        return EXIT_FAILURE;
    }

    // 监听 socket 加入 epoll（ET）
    if (!epoll_add(epoll_fd, server_fd, EPOLLIN | EPOLLET)) {
        return EXIT_FAILURE;
    }

    std::cout << "epoll 服务器启动，监听端口: " << PORT << std::endl;

    // 客户端状态
    std::unordered_map<int, std::string> client_ips;
    std::unordered_map<int, std::string> outbuf;          // 每连接待发送缓冲
    std::unordered_set<int> close_after_send;             // 发送完后关闭

    epoll_event events[MAX_EVENTS];
    char buffer[BUFFER_SIZE];

    // 用于动态修改关注事件
    auto ensure_events = [&](int fd) {
        uint32_t ev = EPOLLIN | EPOLLET | EPOLLRDHUP;
        if (!outbuf[fd].empty()) {
            ev |= EPOLLOUT;
        }
        epoll_mod(epoll_fd, fd, ev);
    };

    // 立即尝试 flush 写缓冲
    auto try_flush = [&](int fd) -> bool {
        std::string& buf = outbuf[fd];
        while (!buf.empty()) {
            ssize_t n = send(fd, buf.data(), buf.size(), MSG_NOSIGNAL);
            if (n > 0) {
                buf.erase(0, static_cast<size_t>(n));
            } else if (n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                // 需要等待可写
                ensure_events(fd); // 确保监听 EPOLLOUT
                return false;      // 仍有剩余
            } else {
                perror("send 失败");
                return false;      // 交由上层关闭
            }
        }
        // 发完了，移除 EPOLLOUT 关注
        ensure_events(fd);
        return true;
    };

    // 6) 事件循环
    while (true) {
        int nfds = epoll_wait(epoll_fd, events, MAX_EVENTS, -1);
        if (nfds == -1) {
            if (errno == EINTR) continue; // 信号中断，继续等待
            perror("epoll_wait 失败");
            break;
        }

        for (int i = 0; i < nfds; ++i) {
            int fd = events[i].data.fd;
            uint32_t evs = events[i].events;

            if (fd == server_fd) {
                // 7) 接受新连接（ET 下循环 accept 直到 EAGAIN）
                while (true) {
                    sockaddr_in client_addr{};
                    socklen_t client_len = sizeof(client_addr);

                    int client_fd;
#if defined(SOCK_CLOEXEC) && defined(SOCK_NONBLOCK)
                    client_fd = accept4(server_fd, (sockaddr*)&client_addr, &client_len,
                                        SOCK_NONBLOCK | SOCK_CLOEXEC);
#else
                    client_fd = accept(server_fd, (sockaddr*)&client_addr, &client_len);
                    if (client_fd != -1) {
                        set_nonblocking(client_fd);
                        set_cloexec(client_fd);
                    }
#endif
                    if (client_fd == -1) {
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            // 没有更多连接
                            break;
                        } else if (errno == EINTR) {
                            continue;
                        } else {
                            perror("accept 失败");
                            break;
                        }
                    }

                    // 注册到 epoll
                    if (!epoll_add(epoll_fd, client_fd, EPOLLIN | EPOLLET | EPOLLRDHUP)) {
                        close(client_fd);
                        continue;
                    }

                    char ipstr[INET_ADDRSTRLEN] = {0};
                    inet_ntop(AF_INET, &client_addr.sin_addr, ipstr, sizeof(ipstr));
                    client_ips[client_fd] = ipstr;

                    std::cout << "新客户端连接: fd=" << client_fd
                              << ", IP=" << ipstr
                              << ", PORT=" << ntohs(client_addr.sin_port) << std::endl;
                }
                continue;
            }

            // 8) 先处理错误/挂断
            if (evs & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
                epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                continue;
            }

            // 9) 可读事件：ET 下读取到 EAGAIN
            if (evs & EPOLLIN) {
                while (true) {
                    ssize_t n = read(fd, buffer, sizeof(buffer));
                    if (n > 0) {
                        std::string msg(buffer, static_cast<size_t>(n));
                        // 按行尾清理（简单处理，多行/半包的复杂协议需更强解析）
                        std::string msg_trim = msg;
                        rtrim_crlf(msg_trim);

                        if (msg_trim == "quit") {
                            std::cout << "客户端[fd=" << fd << "] 请求断开连接" << std::endl;
                            std::string resp = "服务器收到 quit 命令，即将断开连接\n";
                            outbuf[fd] += resp;
                            close_after_send.insert(fd);

                            // 立刻尝试发送
                            if (!try_flush(fd)) {
                                // 若 send 出错（非 EAGAIN），关闭
                                epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                                break;
                            }
                            // 如果发完了，直接关闭
                            if (outbuf[fd].empty()) {
                                epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                            }
                            // 即使没发完，也不再继续读
                            break;
                        } else {
                            std::cout << "客户端[fd=" << fd << "] 发送: " << msg_trim << std::endl;
                            std::string resp = "服务器收到[fd=" + std::to_string(fd) + "]: " + msg_trim + "\n";
                            outbuf[fd] += resp;

                            // 立刻尝试发送，避免不必要的 EPOLLOUT
                            if (!try_flush(fd)) {
                                // 非 EAGAIN 错误
                                epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                                break;
                            }
                        }
                        // 继续读直到 EAGAIN
                        continue;
                    } else if (n == 0) {
                        // 对端正常关闭
                        epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                        break;
                    } else {
                        if (errno == EINTR) continue;
                        if (errno == EAGAIN || errno == EWOULDBLOCK) {
                            // 已无可读数据（ET 模式下必须读到这里）
                            break;
                        }
                        perror("read 失败");
                        epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                        break;
                    }
                }
            }

            // 10) 可写事件：flush 缓冲
            if (evs & EPOLLOUT) {
                if (!outbuf[fd].empty()) {
                    if (!try_flush(fd)) {
                        // 非 EAGAIN 错误
                        epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                        continue;
                    }
                }
                // 若发送完且标记了“发完即关”
                if (outbuf[fd].empty() && close_after_send.count(fd)) {
                    epoll_del_and_close(epoll_fd, fd, outbuf, close_after_send, client_ips);
                    continue;
                }
            }
        }
    }

    close(server_fd);
    close(epoll_fd);
    return 0;
}