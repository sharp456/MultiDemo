//
// Created by work on 25-8-18.
//
// g++ -std=c++17 -O2 dag_scheduler.cpp -pthread -o dag_scheduler
#include <bits/stdc++.h>
using namespace std;

// ----------------- 线程池 -----------------
class ThreadPool {
public:
    explicit ThreadPool(size_t n) : stop(false) {
        for (size_t i = 0; i < n; ++i)
            workers.emplace_back([this] {
                while (true) {
                    function<void()> task;
                    {
                        unique_lock<mutex> lock(queue_mutex);
                        cond.wait(lock, [this] { return stop || !tasks.empty(); });
                        if (stop && tasks.empty()) return;
                        task = move(tasks.front());
                        tasks.pop();
                    }
                    task();
                }
            });
    }
    template <class F>
    void enqueue(F&& f) {
        {
            unique_lock<mutex> lock(queue_mutex);
            tasks.emplace(forward<F>(f));
        }
        cond.notify_one();
    }
    ~ThreadPool() {
        {
            unique_lock<mutex> lock(queue_mutex);
            stop = true;
        }
        cond.notify_all();
        for (thread& w : workers) w.join();
    }
private:
    vector<thread> workers;
    queue<function<void()>> tasks;
    mutex queue_mutex;
    condition_variable cond;
    bool stop;
};

// ----------------- DAG 调度器 -----------------
class DagScheduler {
public:
    struct Node {
        int id;
        int parallelism = 1;                // 并行度
        int done_cnt = 0;                   // 已完成实例计数（改为普通int）
        vector<int> adj;
        function<void(int idx)> user_fn;    // 用户任务代码

        // 添加构造函数
        Node(int id_, int parallelism_, vector<int> adj_, function<void(int)> fn_)
            : id(id_), parallelism(parallelism_), done_cnt(0), adj(move(adj_)), user_fn(move(fn_)) {}
    };

    // 添加节点
    int add_node(int parallelism, function<void(int)> fn) {
        int id = (int)nodes.size();
        nodes.emplace_back(id, parallelism, vector<int>{}, move(fn));
        return id;
    }

    // 添加边 u -> v
    void add_edge(int u, int v) {
        nodes[u].adj.push_back(v);
    }

    // 运行整个 DAG
    bool run() {
        const int n = (int)nodes.size();
        vector<int> in(n, 0);
        // 计算入度
        for (const auto& nd : nodes)
            for (int v : nd.adj) ++in[v];

        // 拓扑排序检查环
        queue<int> q;
        for (int i = 0; i < n; ++i)
            if (in[i] == 0) q.push(i);

        int cnt = 0;
        vector<int> topo;
        while (!q.empty()) {
            int u = q.front(); q.pop();
            topo.push_back(u);
            ++cnt;
            for (int v : nodes[u].adj)
                if (--in[v] == 0) q.push(v);
        }
        if (cnt != n) {
            cerr << "❌ DAG 中存在环，调度失败！\n";
            return false;
        }

        // 初始化入度（再次）
        fill(in.begin(), in.end(), 0);
        for (const auto& nd : nodes)
            for (int v : nd.adj) ++in[v];

        // 调度器线程池
        ThreadPool pool(thread::hardware_concurrency());

        mutex mtx;
        condition_variable cv;

        // 初始就绪节点
        queue<int> ready;
        for (int i = 0; i < n; ++i)
            if (in[i] == 0) ready.push(i);

        // 回调：节点完成一个实例
        auto on_done = [&](int u) {
            unique_lock<mutex> lk(mtx);
            if (++nodes[u].done_cnt == nodes[u].parallelism) {
                for (int v : nodes[u].adj) {
                    if (--in[v] == 0) ready.push(v);
                }
                cv.notify_all();
            }
        };

        // 主调度循环
        while (true) {
            unique_lock<mutex> lk(mtx);
            cv.wait(lk, [&] { return !ready.empty(); });

            while (!ready.empty()) {
                int u = ready.front(); ready.pop();
                lk.unlock();

                for (int i = 0; i < nodes[u].parallelism; ++i) {
                    pool.enqueue([&, u, i] {
                        nodes[u].user_fn(i);      // 执行用户逻辑
                        on_done(u);               // 通知完成
                    });
                }
                lk.lock();
            }

            // 检查是否全部完成
            bool all_done = true;
            for (const auto& nd : nodes)
                if (nd.done_cnt != nd.parallelism) { all_done = false; break; }
            if (all_done) break;
        }
        cout << "✅ 所有任务执行完毕！\n";
        return true;
    }

private:
    vector<Node> nodes;
};

// ----------------- DEMO -----------------
int main() {
    DagScheduler sched;

    /* 构造如下 DAG：
        A(1)   B(3)   C(1)
          \    /  \   /
            D(2)   E(4)
              \    /
                F(1)
    */

    int A = sched.add_node(1, [](int idx) {
        cout << "A 实例 " << idx << " 运行\n";
        this_thread::sleep_for(200ms);
    });
    int B = sched.add_node(3, [](int idx) {
        cout << "B 实例 " << idx << " 运行\n";
        this_thread::sleep_for(200ms);
    });
    int C = sched.add_node(1, [](int idx) {
        cout << "C 实例 " << idx << " 运行\n";
        this_thread::sleep_for(200ms);
    });
    int D = sched.add_node(2, [](int idx) {
        cout << "D 实例 " << idx << " 运行\n";
        this_thread::sleep_for(200ms);
    });
    int E = sched.add_node(4, [](int idx) {
        cout << "E 实例 " << idx << " 运行\n";
        this_thread::sleep_for(200ms);
    });
    int F = sched.add_node(1, [](int idx) {
        cout << "F 实例 " << idx << " 运行\n";
        this_thread::sleep_for(200ms);
    });

    // 依赖关系
    sched.add_edge(A, D);
    sched.add_edge(B, D);
    sched.add_edge(B, E);
    sched.add_edge(C, E);
    sched.add_edge(D, F);
    sched.add_edge(E, F);

    // 启动调度
    if (!sched.run()) return 1;
    return 0;
}