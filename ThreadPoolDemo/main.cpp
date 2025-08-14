#include <iostream>
#include "thread_pool.h"

int main() {
    ThreadPool pool(6);

    // 无返回值任务
    for (int i = 0; i < 10; ++i) {
        pool.enqueue([i]{
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            std::cout << "Task " << i << " finished by thread "
                      << std::this_thread::get_id() << '\n';
        });
    }

    // 有返回值任务
    std::vector< std::future<int> > results;
    for (int i = 1; i <= 5; ++i) {
        results.emplace_back(
            pool.enqueue([](int x){ return x * x; }, i)
        );
    }

    for (auto & f : results)
        std::cout << "Result: " << f.get() << '\n';

    std::cout << "Main thread exiting...\n";
    return 0;
}