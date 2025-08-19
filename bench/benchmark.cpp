// benchmark.cpp
#include "memfs.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <functional>
#include <future>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <string>
#include <thread>
#include <vector>

#if defined(__unix__) || defined(__APPLE__)
#include <sys/resource.h>
#include <sys/time.h>
#endif

using Clock = std::chrono::high_resolution_clock;
using ms    = std::chrono::duration<double, std::milli>;

struct PhaseResult {
    std::vector<double> lat_ms; // per-op latency (ms)
    double avg_ms = 0.0;
};

struct WorkloadStats {
    int n_files = 0;
    int n_threads = 0;
    PhaseResult create_r, write_r, read_r, delete_r;
    double cpu_user_s = 0.0;
    double cpu_sys_s  = 0.0;
    long   max_rss_kb = 0;
};

#if defined(__unix__) || defined(__APPLE__)
static void read_rusage(double& user_s, double& sys_s, long& max_rss_kb) {
    rusage ru{};
    getrusage(RUSAGE_SELF, &ru);
    user_s = ru.ru_utime.tv_sec + ru.ru_utime.tv_usec / 1e6;
    sys_s  = ru.ru_stime.tv_sec + ru.ru_stime.tv_usec / 1e6;
#if defined(__APPLE__)
    // ru_maxrss is in bytes on macOS; on Linux it's KB.
    max_rss_kb = static_cast<long>(ru.ru_maxrss / 1024);
#else
    max_rss_kb = static_cast<long>(ru.ru_maxrss);
#endif
}
#else
static void read_rusage(double& user_s, double& sys_s, long& max_rss_kb) {
    user_s = sys_s = 0.0;
    max_rss_kb = 0;
}
#endif

// -------- Utility: generate filenames and random payloads (32..2048 bytes) --------
static std::vector<std::string> make_names(int n) {
    std::vector<std::string> v; v.reserve(n);
    for (int i = 0; i < n; ++i) v.push_back("file_" + std::to_string(i) + ".txt");
    return v;
}

static std::string random_text(size_t len, std::mt19937& rng) {
    static const char alphabet[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,_-:/";
    std::uniform_int_distribution<int> pick(0, (int)sizeof(alphabet) - 2);
    std::string s; s.resize(len);
    for (size_t i = 0; i < len; ++i) s[i] = alphabet[pick(rng)];
    return s;
}

static std::vector<std::string> make_payloads(int n, unsigned seed = 42) {
    std::mt19937 rng(seed);
    std::uniform_int_distribution<int> sizes(32, 2048); // per spec
    std::vector<std::string> v; v.reserve(n);
    for (int i = 0; i < n; ++i) v.push_back(random_text(sizes(rng), rng));
    return v;
}

// -------- Run a phase in parallel: each op is timed individually --------
template<typename Fn>
static PhaseResult run_phase_parallel(int n, int n_threads, Fn do_one) {
    PhaseResult R; R.lat_ms.resize(n, 0.0);
    n_threads = std::max(1, std::min(n_threads, n));

    auto worker = [&](int tid) {
        int chunk = (n + n_threads - 1) / n_threads;
        int begin = tid * chunk;
        int end   = std::min(n, begin + chunk);
        for (int i = begin; i < end; ++i) {
            auto t0 = Clock::now();
            do_one(i);
            auto t1 = Clock::now();
            R.lat_ms[i] = std::chrono::duration_cast<ms>(t1 - t0).count();
        }
    };

    std::vector<std::thread> threads;
    threads.reserve(n_threads);
    for (int t = 0; t < n_threads; ++t) threads.emplace_back(worker, t);
    for (auto& th : threads) th.join();

    double sum = std::accumulate(R.lat_ms.begin(), R.lat_ms.end(), 0.0);
    R.avg_ms = (n > 0) ? (sum / n) : 0.0;
    return R;
}

static void print_header_once() {
    static bool printed = false;
    if (printed) return;
    printed = true;
    std::cout
      << "workload,threads,"
      << "create_ms,write_ms,read_ms,delete_ms,"
      << "cpu_user_s,cpu_sys_s,max_rss_kb\n";
}

static void print_stats_csv(const WorkloadStats& S) {
    print_header_once();
    std::cout << S.n_files << ","
              << S.n_threads << ","
              << std::fixed << std::setprecision(3)
              << S.create_r.avg_ms << ","
              << S.write_r.avg_ms  << ","
              << S.read_r.avg_ms   << ","
              << S.delete_r.avg_ms << ","
              << std::setprecision(6)
              << S.cpu_user_s << ","
              << S.cpu_sys_s  << ","
              << S.max_rss_kb
              << "\n";
}

static WorkloadStats run_workload(int N, int n_threads) {
    WorkloadStats out;
    out.n_files = N;
    out.n_threads = n_threads;

    MemFS fs;
    auto names    = make_names(N);
    auto payloads = make_payloads(N);

    // CPU/memory before
    double u0 = 0, s0 = 0; long rss0 = 0;
    read_rusage(u0, s0, rss0);

    // ---- CREATE ----
    out.create_r = run_phase_parallel(N, n_threads, [&](int i) {
        // Expect true; but we deliberately ignore errors to keep run going.
        (void)fs.create(names[i]);
    });

    // ---- WRITE ----
    out.write_r = run_phase_parallel(N, n_threads, [&](int i) {
        // If not created, write() returns false per your API
        (void)fs.write(names[i], payloads[i]);
    });

    // ---- READ ----
    out.read_r = run_phase_parallel(N, n_threads, [&](int i) {
        (void)fs.read(names[i]); // returns pair<bool,string>
    });

    // ---- DELETE ----
    out.delete_r = run_phase_parallel(N, n_threads, [&](int i) {
        (void)fs.remove(names[i]);
    });

    // CPU/memory after
    double u1 = 0, s1 = 0; long rss1 = 0;
    read_rusage(u1, s1, rss1);
    out.cpu_user_s = std::max(0.0, u1 - u0);
    out.cpu_sys_s  = std::max(0.0, s1 - s0);
    out.max_rss_kb = std::max(rss0, rss1);

    return out;
}

int main(int argc, char** argv) {
    // Default workloads and threads per assignment
    std::vector<int> Ns       = {100, 1000, 10000};
    std::vector<int> threads  = {1, 2, 4, 8, 16};

    // Optional CLI: ./bench_memfs [N ...] --threads t1 t2 ...
    // Example: ./bench_memfs 100 500 --threads 1 4 8
    std::vector<int> customN;
    std::vector<int> customT;
    bool parse_threads = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--threads") { parse_threads = true; continue; }
        if (parse_threads) customT.push_back(std::max(1, std::atoi(a.c_str())));
        else               customN.push_back(std::max(1, std::atoi(a.c_str())));
    }
    if (!customN.empty()) Ns = customN;
    if (!customT.empty()) threads = customT;

    // Run matrix
    for (int N : Ns) {
        for (int T : threads) {
            WorkloadStats S = run_workload(N, T);
            print_stats_csv(S);
        }
    }
    return 0;
}
