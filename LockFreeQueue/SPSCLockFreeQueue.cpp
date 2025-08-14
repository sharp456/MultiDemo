//
// Created by work on 25-8-14.
//

#include <atomic>
#include <iostream>
#include <thread>
using namespace std;

template<typename T>
class SPSCQueue {
    alignas(64) std::atomic<size_t> head{0};
    alignas(64) std::atomic<size_t> tail{0};
    static constexpr size_t N = 1024;          // 固定容量
    T buf[N];

public:
    bool push(const T& v) {
        size_t h = head.load(std::memory_order_relaxed);
        size_t t = tail.load(std::memory_order_acquire);
        if ((h - t) >= N) return false;       // 满
        buf[h & (N-1)] = v;
        head.store(h + 1, std::memory_order_release);
        return true;
    }

    bool pop(T& v) {
        size_t t = tail.load(std::memory_order_relaxed);
        size_t h = head.load(std::memory_order_acquire);
        if (t == h) return false;               // 空
        v = buf[t & (N-1)];
        tail.store(t + 1, std::memory_order_release);
        return true;
    }
};

// 演示：单生产者单消费者
int main() {
    SPSCQueue<int> q;
    auto prod = [&q] { for (int i=0;i<100;++i) while(!q.push(i)); };
    auto cons = [&q] {
        int v; for (int i=0;i<100;++i) { while(!q.pop(v)); cout<<v<<" "; }
    };

    thread p(prod), c(cons);
    p.join(); c.join();
}