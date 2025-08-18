//
// Created by work on 25-8-18.
//
#include <bits/stdc++.h>
using namespace std;

// 拓扑排序（Kahn 算法）
bool topoSort(int n, const vector<vector<int>>& adj, vector<int>& order) {
    vector<int> in(n, 0);
    for (int u = 0; u < n; ++u)
        for (int v : adj[u]) ++in[v];

    queue<int> q;
    for (int i = 0; i < n; ++i)
        if (in[i] == 0) q.push(i);

    while (!q.empty()) {
        int u = q.front(); q.pop();
        order.push_back(u);
        for (int v : adj[u])
            if (--in[v] == 0) q.push(v);
    }
    return (int)order.size() == n; // 若等于 n 则无环
}

int main() {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    cout << "请输入顶点数 n 和边数 m：";
    int n, m;
    if (!(cin >> n >> m)) return 0;

    vector<vector<int>> adj(n);
    cout << "接下来输入 m 条有向边 (u v)，表示 u -> v：\n";
    for (int i = 0; i < m; ++i) {
        int u, v; cin >> u >> v;
        if (u < 0 || u >= n || v < 0 || v >= n) {
            cerr << "顶点编号越界！\n";
            return 0;
        }
        adj[u].push_back(v);
    }

    vector<int> order;
    if (topoSort(n, adj, order)) {
        cout << "一个合法拓扑序列为：\n";
        for (int v : order) cout << v << ' ';
        cout << '\n';
    } else {
        cout << "图中存在环，无法进行拓扑排序！\n";
    }
    return 0;
}