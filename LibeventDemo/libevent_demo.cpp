//
// Created by work on 2025/8/21.
//
#include <event2/event.h>
#include <event2/listener.h>
#include <event2/bufferevent.h>
#include <event2/buffer.h>

#include <arpa/inet.h>
#include <signal.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>

// 读回调：把输入零拷贝搬到输出，实现 Echo
static void on_read(struct bufferevent* bev, void* ctx) {
    evbuffer* in  = bufferevent_get_input(bev);
    evbuffer* out = bufferevent_get_output(bev);
    // 直接把所有输入拼到输出（零拷贝拼接）
    evbuffer_add_buffer(out, in);
}

// 事件回调：处理 EOF/ERROR/超时/连接成功等
static void on_event(struct bufferevent* bev, short what, void* ctx) {
    if (what & BEV_EVENT_CONNECTED) {
        // 主动发起连接时会触发，这里是服务端，一般用不到
        return;
    }
    if (what & (BEV_EVENT_EOF | BEV_EVENT_ERROR | BEV_EVENT_TIMEOUT)) {
        // 结束时释放 bufferevent（会自动关闭 fd，见创建时的选项）
        bufferevent_free(bev);
    }
}

// 新连接回调：为 fd 创建 bufferevent，配置回调/水位/超时
static void on_accept(struct evconnlistener* listener,
                      evutil_socket_t fd,
                      struct sockaddr* addr, int socklen,
                      void* ctx) {
    event_base* base = evconnlistener_get_base(listener);

    // 保险起见设为非阻塞（一般 evconnlistener 接入的 fd 已是非阻塞）
    evutil_make_socket_nonblocking(fd);

    bufferevent* bev = bufferevent_socket_new(
        base, fd, BEV_OPT_CLOSE_ON_FREE | BEV_OPT_DEFER_CALLBACKS);
    if (!bev) {
        close(fd);
        return;
    }

    bufferevent_setcb(bev, on_read, nullptr, on_event, nullptr);

    // 背压：限制读缓冲最大 1MB，防止被大流量打爆内存
    bufferevent_setwatermark(bev, EV_READ, 0, 1 << 20);

    // 读/写方向独立超时（这里都设为 60s）
    timeval tv = {60, 0};
    bufferevent_set_timeouts(bev, &tv, &tv);

    // 启用读写事件
    bufferevent_enable(bev, EV_READ | EV_WRITE);
}

// 信号回调：优雅退出事件循环
static void on_signal(evutil_socket_t, short, void* arg) {
    event_base* base = static_cast<event_base*>(arg);
    fprintf(stderr, "\nSignal received, exiting...\n");
    event_base_loopexit(base, nullptr); // 也可传入超时，延迟退出
}

int main() {
    // 避免写已关闭的 socket 导致进程收到 SIGPIPE 退出
    signal(SIGPIPE, SIG_IGN);

    event_base* base = event_base_new();
    if (!base) {
        fprintf(stderr, "Could not init event_base\n");
        return 1;
    }

    // 绑定 0.0.0.0:8080
    sockaddr_in sin{};
    sin.sin_family = AF_INET;
    sin.sin_addr.s_addr = htonl(INADDR_ANY);
    sin.sin_port = htons(8080);

    // 监听器：自动设置非阻塞、错误处理、回调分发
    evconnlistener* listener = evconnlistener_new_bind(
        base, on_accept, nullptr,
        LEV_OPT_REUSEABLE | LEV_OPT_CLOSE_ON_FREE,
        -1, // backlog，-1 使用系统默认
        reinterpret_cast<sockaddr*>(&sin), sizeof(sin)
    );
    if (!listener) {
        fprintf(stderr, "Could not create evconnlistener (port in use?)\n");
        event_base_free(base);
        return 1;
    }

    // 捕获 Ctrl+C
    event* sigint = evsignal_new(base, SIGINT, on_signal, base);
    event_add(sigint, nullptr);

    fprintf(stderr, "Echo server started on 0.0.0.0:8080\n");
    event_base_dispatch(base); // 进入事件循环（阻塞，直到退出）

    // 退出清理
    evconnlistener_free(listener);
    event_free(sigint);
    event_base_free(base);
    return 0;
}