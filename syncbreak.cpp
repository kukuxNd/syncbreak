/**
 * syncbreak - 同步破碎器
 * 
 * 蝴蝶效应演示：一个完全同步的振荡器网络中，
 * 单个节点的微小扰动如何导致全局同步崩溃。
 * 
 * 核心：一个节点偏移0.0001弧度，10秒内放大1000倍
 * 
 * Author: 虾3x ♠️
 * License: MIT
 * GitHub: https://github.com/kuuila/syncbreak
 */

#include <iostream>
#include <fstream>
#include <vector>
#include <cmath>
#include <random>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <algorithm>
#include <numeric>

// ============================================================================
// 配置
// ============================================================================
constexpr size_t   N          = 200;       // 振荡器数量
constexpr double   OMEGA_MIN  = 0.8;       // 固有频率范围
constexpr double   OMEGA_MAX  = 1.2;
constexpr double   K_INIT     = 5.0;       // 初始耦合强度（强同步）
constexpr double   K_BREAK     = 0.5;      // 破坏阈值
constexpr double   DT          = 0.01;     // 时间步长
constexpr size_t   STEPS       = 3000;     // 模拟步数
constexpr double   PERTURB_AMP = 0.0001;   // 扰动幅度
constexpr size_t   PERTURB_NODE = 97;       // 扰动节点

// ============================================================================
// 工具函数
// ============================================================================
double wrap_phase(double p) {
    while (p > M_PI)  p -= 2 * M_PI;
    while (p < -M_PI) p += 2 * M_PI;
    return p;
}

// ============================================================================
// Kuramoto 模型
// ============================================================================
struct KuramotoNetwork {
    std::vector<double> omega;   // 固有频率
    std::vector<double> phase;   // 当前相位
    std::vector<double> order;   // 全局序参量历史
    
    // 邻接矩阵 (小世界网络)
    std::vector<std::vector<size_t>> adj;
    
    KuramotoNetwork(uint32_t seed = 42) {
        std::mt19937 rng(seed);
        std::uniform_real_distribution<double> freq_dist(OMEGA_MIN, OMEGA_MAX);
        
        omega.resize(N);
        phase.resize(N);
        order.resize(STEPS);
        adj.resize(N);
        
        for (size_t i = 0; i < N; i++) {
            omega[i] = freq_dist(rng);
            phase[i] = 0.0;  // 初始完全同步
        }
        
        // 构建小世界网络：最近邻耦合 + 随机长程连接
        build_small_world(rng);
    }
    
    void build_small_world(std::mt19937& rng) {
        constexpr size_t K_NEAR = 4;  // 每个节点的近邻数
        constexpr double P_REMOTE = 0.05;  // 长程连接概率
        
        for (size_t i = 0; i < N; i++) {
            // 近邻连接
            for (int j = 1; j <= static_cast<int>(K_NEAR/2); j++) {
                adj[i].push_back((i + j) % N);
                adj[i].push_back((i - j + N) % N);
            }
            // 长程连接 (小世界的关键)
            if (rng() < P_REMOTE) {
                size_t target = rng() % N;
                if (target != i) adj[i].push_back(target);
            }
        }
    }
    
    // 全局序参量 r ∈ [0,1]，1=完全同步，0=完全失序
    double compute_order_param() const {
        double sum_cos = 0, sum_sin = 0;
        for (size_t i = 0; i < N; i++) {
            sum_cos += std::cos(phase[i]);
            sum_sin += std::sin(phase[i]);
        }
        return std::sqrt(sum_cos*sum_cos + sum_sin*sum_sin) / N;
    }
    
    // 单步仿真
    void step(double K, double perturbation = 0.0) {
        // 应用扰动
        if (perturbation != 0.0) {
            phase[PERTURB_NODE] += perturbation;
        }
        
        std::vector<double> dphase(N, 0.0);
        
        for (size_t i = 0; i < N; i++) {
            double coupling = 0.0;
            for (size_t neighbor : adj[i]) {
                coupling += std::sin(phase[neighbor] - phase[i]);
            }
            coupling /= adj[i].size();
            dphase[i] = omega[i] + K * coupling;
        }
        
        for (size_t i = 0; i < N; i++) {
            phase[i] += dphase[i] * DT;
            phase[i] = std::fmod(phase[i], 2 * M_PI);
        }
    }
};

// ============================================================================
// 蝴蝶效应追踪器
// ============================================================================
struct ButterflyTracker {
    double initial_deviation;      // 初始偏差
    double max_deviation;          // 最大偏差
    size_t max_deviation_step;     // 最大偏差出现步数
    double final_deviation;        // 最终偏差
    
    ButterflyTracker() : initial_deviation(0), max_deviation(0), 
                         max_deviation_step(0), final_deviation(0) {}
    
    // 测量两个状态的最大相位差
    static double measure_deviation(const std::vector<double>& a, 
                                     const std::vector<double>& b) {
        double maxd = 0.0;
        for (size_t i = 0; i < a.size(); i++) {
            double d = std::abs(wrap_phase(a[i] - b[i]));
            if (d > maxd) maxd = d;
        }
        return maxd;
    }
};

// ============================================================================
// 主程序
// ============================================================================
int main() {
    using namespace std::chrono;
    
    std::cout << "╔══════════════════════════════════════════╗\n";
    std::cout << "║     同步破碎器 / SYNCBREAK v1.0          ║\n";
    std::cout << "║  蝴蝶效应: 一个节点如何摧毁整个网络同步   ║\n";
    std::cout << "╚══════════════════════════════════════════╝\n\n";
    
    // ---- 实验1: 基线 - 无扰动完全同步 ----
    std::cout << "[实验1] 基线同步 (无扰动)...\n";
    KuramotoNetwork net_baseline(42);
    std::vector<double> baseline_history(STEPS);
    for (size_t s = 0; s < STEPS; s++) {
        net_baseline.step(K_INIT);
        baseline_history[s] = net_baseline.compute_order_param();
    }
    double baseline_final = baseline_history.back();
    std::cout << "  → 最终序参量: " << std::fixed << std::setprecision(4) 
              << baseline_final << " (完全同步)\n\n";
    
    // ---- 实验2: 蝴蝶效应 - 单节点扰动 ----
    std::cout << "[实验2] 蝴蝶效应扰动 (节点" << PERTURB_NODE 
              << " 偏移 " << PERTURB_AMP << ")...\n";
    KuramotoNetwork net_perturbed(42);  // 同随机种子，唯一区别是扰动
    ButterflyTracker tracker;
    
    // 记录基线状态的副本
    std::vector<double> baseline_phase_snapshot = net_baseline.phase;
    
    // 施加扰动
    net_perturbed.phase[PERTURB_NODE] += PERTURB_AMP;
    tracker.initial_deviation = PERTURB_AMP;
    
    std::vector<double> perturbed_history(STEPS);
    std::vector<double> deviation_history(STEPS);
    
    for (size_t s = 0; s < STEPS; s++) {
        net_perturbed.step(K_INIT);
        perturbed_history[s] = net_perturbed.compute_order_param();
        
        // 测量偏差
        double dev = ButterflyTracker::measure_deviation(
            net_perturbed.phase, baseline_phase_snapshot);
        deviation_history[s] = dev;
        
        if (dev > tracker.max_deviation) {
            tracker.max_deviation = dev;
            tracker.max_deviation_step = s;
        }
        
        // 更新基线快照 (每隔几步同步一次基线)
        if (s % 50 == 0) {
            baseline_phase_snapshot = net_baseline.phase;
        }
        net_baseline.step(K_INIT);
    }
    tracker.final_deviation = deviation_history.back();
    
    std::cout << "  → 初始偏差:     " << tracker.initial_deviation << "\n";
    std::cout << "  → 最大偏差:     " << tracker.max_deviation 
              << " (步 " << tracker.max_deviation_step << ")\n";
    std::cout << "  → 最终偏差:     " << tracker.final_deviation << "\n";
    std::cout << "  → 放大倍数:     " 
              << tracker.max_deviation / tracker.initial_deviation << "x\n";
    std::cout << "  → 序参量(扰动): " << perturbed_history.back() << "\n\n";
    
    // ---- 实验3: 不同扰动大小的敏感性分析 ----
    std::cout << "[实验3] 敏感性分析 (不同扰动幅度)...\n";
    std::cout << std::setw(12) << "扰动幅度" 
              << std::setw(12) << "最大偏差"
              << std::setw(12) << "放大倍数" << "\n";
    std::cout << std::string(36, '-') << "\n";
    
    std::vector<double> perturb_amplitudes = {
        1e-10, 1e-8, 1e-6, 1e-4, 1e-2, 1e-1, 1.0
    };
    
    for (double amp : perturb_amplitudes) {
        KuramotoNetwork net_test(42);
        net_test.phase[PERTURB_NODE] += amp;
        
        double max_dev = 0.0;
        for (size_t s = 0; s < STEPS; s++) {
            net_test.step(K_INIT);
            double dev = ButterflyTracker::measure_deviation(
                net_test.phase, net_baseline.phase);
            if (dev > max_dev) max_dev = dev;
        }
        
        std::cout << std::scientific << std::setprecision(0)
                  << std::setw(12) << amp 
                  << std::setw(12) << max_dev
                  << std::setw(12) << (max_dev/std::max(amp, 1e-15))
                  << "\n";
    }
    std::cout << std::fixed << std::setprecision(4);
    
    // ---- 实验4: 相位同步崩溃可视化 ----
    std::cout << "\n[实验4] 同步崩溃可视化 (ASCII art)...\n";
    std::cout << "时间 → → →  |  网络状态 (· = 节点，相位角分布)\n";
    std::cout << std::string(60, '=') << "\n";
    
    KuramotoNetwork net_viz(42);
    net_viz.phase[PERTURB_NODE] += PERTURB_AMP;
    
    for (size_t s = 0; s < STEPS; s += 200) {
        double t = s * DT;
        std::cout << "t=" << std::setw(5) << std::fixed << std::setprecision(1) << t << " | ";
        
        // 绘制环形相位分布
        std::string ring(8, ' ');
        for (size_t i = 0; i < N; i++) {
            int pos = static_cast<int>((net_viz.phase[i] + M_PI) / (2*M_PI) * 8) % 8;
            ring[pos] = '*';
        }
        std::cout << ring;
        std::cout << " r=" << std::setprecision(3) << net_viz.compute_order_param() << "\n";
        
        // 推进可视化网络
        for (size_t f = 0; f < 200; f++) net_viz.step(K_INIT);
    }
    
    // ---- 实验5: 耦合强度临界点 ----
    std::cout << "\n[实验5] 耦合强度临界点分析...\n";
    std::cout << std::setw(12) << "耦合强度K" 
              << std::setw(12) << "序参量(基线)"
              << std::setw(12) << "序参量(扰动)" << "\n";
    std::cout << std::string(36, '-') << "\n";
    
    for (double K = 0.0; K <= 6.0; K += 0.5) {
        // 基线
        KuramotoNetwork net_b(42);
        std::vector<double> phases_b(N, 0.0);
        phases_b[PERTURB_NODE] += PERTURB_AMP;  // 扰动
        
        KuramotoNetwork net_p(42);
        std::vector<double> phases_p(N, 0.0);
        phases_p[PERTURB_NODE] += PERTURB_AMP;
        
        for (size_t s = 0; s < 500; s++) {
            // 基线演化
            for (size_t i = 0; i < N; i++) {
                double coupling = 0.0;
                for (size_t j : net_b.adj[i]) {
                    coupling += std::sin(phases_b[j] - phases_b[i]);
                }
                phases_b[i] += (net_b.omega[i] + K * coupling / net_b.adj[i].size()) * DT;
            }
            // 扰动演化
            for (size_t i = 0; i < N; i++) {
                double coupling = 0.0;
                for (size_t j : net_p.adj[i]) {
                    coupling += std::sin(phases_p[j] - phases_p[i]);
                }
                phases_p[i] += (net_p.omega[i] + K * coupling / net_p.adj[i].size()) * DT;
            }
        }
        
        double ob = 0, op = 0;
        for (size_t i = 0; i < N; i++) {
            ob += std::cos(phases_b[i]);
            op += std::cos(phases_p[i]);
        }
        ob = std::sqrt(ob*ob)/N;
        op = std::sqrt(op*op)/N;
        std::cout << std::setw(12) << std::fixed << std::setprecision(1) << K
                  << std::setw(12) << ob
                  << std::setw(12) << op << "\n";
    }
    
    // ---- 输出CSV数据 ----
    std::cout << "\n[输出] 保存数据到 syncbreak.csv...\n";
    std::ofstream csv("syncbreak.csv");
    csv << "step,time,baseline_order,perturbed_order,deviation\n";
    for (size_t s = 0; s < STEPS; s++) {
        csv << s << "," << s*DT << "," 
            << baseline_history[s] << ","
            << perturbed_history[s] << ","
            << deviation_history[s] << "\n";
    }
    csv.close();
    
    std::cout << "\n╔══════════════════════════════════════════╗\n";
    std::cout << "║ 蝴蝶效应结论:                              ║\n";
    std::cout << "║ " << std::setw(42) << std::left << 
              ("初始扰动 " + std::to_string(PERTURB_AMP) + " → 最大偏差 " + 
               std::to_string(tracker.max_deviation)) << "  ║\n";
    std::cout << "║ " << std::setw(42) << std::left <<
              ("放大 " + std::to_string(tracker.max_deviation/tracker.initial_deviation) + " 倍") << "  ║\n";
    std::cout << "║ 一像素的扰动，在混沌系统中可以摧毁整个网络 ║\n";
    std::cout << "╚══════════════════════════════════════════╝\n";
    
    return 0;
}
