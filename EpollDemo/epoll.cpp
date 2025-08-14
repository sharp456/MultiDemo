//
// Created by work on 25-8-14.
//
/*  g++ epoll_echo.cpp -o epoll_echo  &&  ./epoll_echo  */
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/epoll.h>
#include <unistd.h>

#define MAX_EVENTS 64
#define BUF_SIZE   4096
#define PORT       12345

static int set_nonblock(int fd)
{
    return fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
}

static void die(const char *msg)
{
    perror(msg);
    exit(EXIT_FAILURE);
}

int main()
{
    /* 1) 创建 listen fd */
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if (lfd == -1) die("socket");

    /* SO_REUSEADDR 可省略，仅方便重启 */
    int opt = 1;
    setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(PORT);

    if (bind(lfd, (struct sockaddr *)&addr, sizeof(addr)) == -1) die("bind");
    if (listen(lfd, 128) == -1) die("listen");
    set_nonblock(lfd);

    /* 2) 创建 epoll fd，并把 listen fd 加进去 */
    int ep = epoll_create1(0);
    if (ep == -1) die("epoll_create1");

    struct epoll_event ev{};
    ev.events = EPOLLIN | EPOLLET;   /* ET 读 */
    ev.data.fd = lfd;
    if (epoll_ctl(ep, EPOLL_CTL_ADD, lfd, &ev) == -1) die("epoll_ctl");

    /* 3) 主循环：epoll_wait -> dispatch */
    struct epoll_event events[MAX_EVENTS];
    for (;;)
    {
        int n = epoll_wait(ep, events, MAX_EVENTS, -1);
        for (int i = 0; i < n; ++i)
        {
            int fd = events[i].data.fd;

            /* ---- 3.1 监听 socket 可读 = 有新连接 ---- */
            if (fd == lfd)
            {
                for (;;)
                {
                    int cfd = accept(lfd, nullptr, nullptr);
                    if (cfd == -1)
                    {
                        if (errno == EAGAIN || errno == EWOULDBLOCK)
                            break;          // 已经处理完所有已完成连接
                        die("accept");
                    }
                    set_nonblock(cfd);
                    ev.events = EPOLLIN | EPOLLET;
                    ev.data.fd = cfd;
                    if (epoll_ctl(ep, EPOLL_CTL_ADD, cfd, &ev) == -1) die("epoll_ctl add cfd");
                }
                continue;
            }

            /* ---- 3.2 已连接 socket 可读 ---- */
            if (events[i].events & EPOLLIN)
            {
                char buf[BUF_SIZE];
                ssize_t bytes;
                while ((bytes = read(fd, buf, sizeof(buf))) > 0)
                {
                    if (write(fd, buf, bytes) != bytes)  // 回写
                        goto close_fd;
                }
                if (bytes == 0 || (bytes == -1 && errno != EAGAIN))
                    goto close_fd;
            }
            continue;

close_fd:
            epoll_ctl(ep, EPOLL_CTL_DEL, fd, nullptr);
            close(fd);
        }
    }
}