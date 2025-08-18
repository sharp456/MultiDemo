//
// Created by work on 25-8-14.
//
//  g++ -std=c++17 token_bucket.cpp -o tb && ./tb
#include <iostream>
#include <chrono>
#include <thread>

class TokenBucket {
public:
    TokenBucket(double rate, std::size_t capacity)
        : rate_(rate),
          capacity_(capacity),
          tokens_(capacity),
          last_time_(std::chrono::steady_clock::now()) {}

    // 返回 true = 放行，false = 拒绝
    bool consume(std::size_t tokens = 1) {
        refill();
        if (tokens_ >= tokens) {
            tokens_ -= tokens;
            return true;
        }
        return false;
    }

private:
    void refill() {
        using namespace std::chrono;
        auto now = steady_clock::now();
        double elapsed = duration<double>(now - last_time_).count(); // 秒
        last_time_ = now;

        // 防止长时间未调用导致的溢出
        tokens_ = std::min(capacity_, tokens_ + static_cast<std::size_t>(elapsed * rate_));
    }

    double rate_;           // 令牌每秒产生速率
    std::size_t capacity_;  // 桶容量
    std::size_t tokens_; // 当前令牌数
    std::chrono::steady_clock::time_point last_time_;
};

int main() {
    TokenBucket tb(5.0, 10); // 每秒 5 令牌，桶容量 10

    // 20 次发包测试：人为制造“突突停停”
    for (int i = 1; i <= 20; ++i) {
        bool ok = tb.consume(3); // 每个包消耗 3 个令牌
        std::cout << "Packet " << i << ": "
                  << (ok ? "✅ passed" : "❌ dropped") << '\n';

        // 让突发更明显：前 3 次连发，之后每次发完等 200 ms
        if (i > 3) std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    return 0;
}