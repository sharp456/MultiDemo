//
// Created by work on 25-8-14.
//

// echo_actor.cpp
#include <arpa/inet.h>
#include <condition_variable>
#include <event2/bufferevent.h>
#include <event2/event.h>
#include <event2/buffer.h>
#include <event2/listener.h>
#include <iostream>
#include <mutex>
#include <optional>
#include <queue>
#include <string>
#include <thread>
#include <vector>

// ========= Mailbox =========
class Mailbox {
    std::queue<std::string> q_;
    std::mutex m_;
    std::condition_variable cv_;
    bool stop_{false};

public:
    void push(std::string msg) {
        std::lock_guard lg(m_);
        bool was_empty = q_.empty();
        q_.push(std::move(msg));
        if (was_empty) cv_.notify_one();
    }

    std::optional<std::string> pop() {
        std::unique_lock lg(m_);
        cv_.wait(lg, [this] { return stop_ || !q_.empty(); });
        if (q_.empty()) return std::nullopt;          // stop
        auto msg = std::move(q_.front());
        q_.pop();
        return msg;
    }

    void shutdown() {
        {
            std::lock_guard lg(m_);
            stop_ = true;
        }
        cv_.notify_all();
    }
};

// ========= Actor =========
class Actor {
    Mailbox mailbox_;
public:
    virtual void receive(std::string_view) = 0;
    Mailbox& inbox() { return mailbox_; }
    virtual ~Actor() = default;
};

// ===== EchoActor ======
class EchoActor : public Actor {
    int fd_;
public:
    explicit EchoActor(int fd) : fd_(fd) {}
    void receive(std::string_view msg) override {
        send(fd_, msg.data(), msg.size(), 0);
    }
};

// ===== Scheduler / Worker Pool =====
class Scheduler {
    std::vector<std::thread> pool_;
    std::atomic<bool> stop_{false};
public:
    explicit Scheduler(size_t n = 2) {
        for (size_t i = 0; i < n; ++i)
            pool_.emplace_back(&Scheduler::worker, this);
    }
    void spawn(std::shared_ptr<Actor> a) {
        pool_.emplace_back(&Scheduler::worker_loop, this, a);
    }
    void stop() {
        stop_ = true;
        for (auto& t : pool_) t.join();
    }
private:
    void worker_loop(std::shared_ptr<Actor> a) {
        while (!stop_) {
            auto msg = a->inbox().pop();
            if (!msg) break;              // shutdown
            a->receive(*msg);
        }
    }
    void worker() {}                      // stub
};

// ===== libevent Bridge =====
static struct event_base *base;
static Scheduler gSched;

static void on_accept(struct evconnlistener *listener,
                      evutil_socket_t fd,
                      sockaddr *, int, void *) {
    auto actor = std::make_shared<EchoActor>(fd);
    gSched.spawn(actor);

    struct bufferevent *bev = bufferevent_socket_new(base, fd, BEV_OPT_CLOSE_ON_FREE);

    // 使用 shared_ptr 的副本确保生命周期
    auto *actor_ptr = new std::shared_ptr<Actor>(actor);

    bufferevent_setcb(bev,
                      [](struct bufferevent *bev, void *arg) {
                          auto *act_ptr = static_cast<std::shared_ptr<Actor>*>(arg);
                          struct evbuffer *input = bufferevent_get_input(bev);
                          size_t len = evbuffer_get_length(input);
                          if (len > 0) {
                              char *data = (char*)evbuffer_pullup(input, len);
                              (*act_ptr)->inbox().push(std::string(data, len));
                              evbuffer_drain(input, len);
                          }
                      },
                      nullptr,
                      [](struct bufferevent *bev, short events, void *arg) {
                          auto *act_ptr = static_cast<std::shared_ptr<Actor>*>(arg);
                          if (events & (BEV_EVENT_EOF | BEV_EVENT_ERROR)) {
                              // 通知actor关闭
                              (*act_ptr)->inbox().shutdown();
                              delete act_ptr;  // 清理shared_ptr
                              bufferevent_free(bev);
                          }
                      },
                      actor_ptr);
    bufferevent_enable(bev, EV_READ);
}

int main() {
    base = event_base_new();
    sockaddr_in sin{};
    sin.sin_family = AF_INET;
    sin.sin_port = htons(5555);
    evconnlistener *listener = evconnlistener_new_bind(
        base, on_accept, nullptr,
        LEV_OPT_REUSEABLE | LEV_OPT_CLOSE_ON_FREE,
        -1, (sockaddr*)&sin, sizeof(sin));

    // 单独线程跑 libevent
    std::thread io([&] { event_base_dispatch(base); });

    std::cout << "Listening on :5555\n";
    std::cout << "Press ENTER to exit...\n";
    std::cin.get();

    evconnlistener_free(listener);
    event_base_loopexit(base, nullptr);
    io.join();
    gSched.stop();
    return 0;
}