// // src/server.cpp
// #include "memfs.h"
// #include <iostream>
// #include <sstream>
// #include <string>
// #include <vector>
// #include <algorithm>
// #include <limits>
// #include <cstring>
// #include <sys/types.h>
// #include <sys/socket.h>
// #include <netinet/in.h>
// #include <arpa/inet.h>
// #include <unistd.h>
// #include <thread>
// #include <atomic>
// #include <queue>                 // WHY: FIFO storage
// #include <mutex>                 // WHY: mutual exclusion for queue
// #include <condition_variable>    // WHY: block/wake consumers
// #include <future>                // WHY: return results from workers to clients
// #include <memory>                // WHY: smart pointers for globals
// // #include "concurrentqueue.h" 
// // send one line (with trailing \n)
// static size_t g_max_payload = 16 * 1024 * 1024; // default

// static bool send_line(int fd, const std::string& s) {
//     std::string line = s + "\n";
//     ssize_t n = send(fd, line.data(), line.size(), 0);
//     return n == (ssize_t)line.size();
// }

// // read one line (accepts \n or \r\n)
// static bool recv_line(int fd, std::string& out) {
//     out.clear();
//     char c;
//     while (true) {
//         ssize_t n = recv(fd, &c, 1, 0);
//         if (n == 0) return false;  // peer closed
//         if (n < 0)  return false;  // error
//         if (c == '\n') break;
//         if (c != '\r') out.push_back(c);
//     }
//     return true;
// }

// // per-connection handler (AUTH -> command loop -> close)

// // WHY: Represents one command to execute and a way to send back the reply.
// // struct Job {
// //     std::string line;              // the command line (e.g., "WRITE a hello")
// //     MemFS* fs;                     // per-connection filesystem to operate on
// //     std::string persist_file;      // per-user persistence path
// //     std::promise<std::string> done;// worker fulfills with the reply line(s)
// //     // NOTE: For multi-line replies like LS, we'll later extend this to vector<string>
// // };

// // WHY: Represents one command to execute and a way to send back the reply(s).
// struct Job {
//     std::string line;                      // the command line (e.g., "WRITE a hello")
//     MemFS* fs;                             // per-connection filesystem to operate on
//     std::string persist_file;              // per-user persistence path
//     std::promise<std::vector<std::string>> done; // worker fulfills with reply lines
// };

// // static moodycamel::ConcurrentQueue<Job> g_job_queue;

// template <typename T>
// // class BlockingQueue {
// // public:
// //     // push a new item into the queue




// //     void push(T item) {
// //         std::lock_guard<std::mutex> lk(m_);  // lock for thread safety
// //         if (closed_) return;                 // if queue closed, ignore
// //         q_.push(std::move(item));            // put item into FIFO queue
// //         cv_.notify_one();                    // wake up one waiting consumer
// //     }

// //     // pop one item from the queue; blocks if empty
// //     // returns false if queue is closed AND drained
// //     bool pop(T& out) {
// //         std::unique_lock<std::mutex> lk(m_); // lock with unique_lock (needed for cv_.wait)
// //         // wait until queue not empty OR closed
// //         cv_.wait(lk, [this]{ return closed_ || !q_.empty(); });

// //         if (q_.empty()) return false;        // queue closed and drained
// //         out = std::move(q_.front());         // move item out
// //         q_.pop();                            // remove from queue
// //         return true;                         // success
// //     }

// //     // close the queue: no new pushes, wake all waiting threads
// //     void close() {
// //         std::lock_guard<std::mutex> lk(m_);
// //         closed_ = true;                      // mark as closed
// //         cv_.notify_all();                    // wake all waiting consumers
// //     }

// //     // check if queue is empty
// //     bool empty() const {
// //         std::lock_guard<std::mutex> lk(m_);
// //         return q_.empty();
// //     }

// // private:
// //     mutable std::mutex m_;                   // protects queue + closed flag
// //     std::condition_variable cv_;             // used to block/wake consumers
// //     std::queue<T> q_;                        // FIFO queue
// //     bool closed_ = false;                    // marks if queue has been closed
// // };


// // global job queue pointer; will be created when we start workers
// // static std::unique_ptr<BlockingQueue<Job>> g_job_queue;

// // Non-blocking job queue using try_pop
// // class TryQueue {
// // public:
// //     void push(Job j) {
// //         std::lock_guard<std::mutex> lock(m_);
// //         q_.push(std::move(j));
// //     }

// //     bool try_pop(Job& job) {
// //         std::lock_guard<std::mutex> lock(m_);
// //         if (q_.empty()) return false;
// //         job = std::move(q_.front());
// //         q_.pop();
// //         return true;
// //     }

// //     bool empty() const {
// //         std::lock_guard<std::mutex> lock(m_);
// //         return q_.empty();
// //     }

// // private:
// //     mutable std::mutex m_;
// //     std::queue<Job> q_;
// // };

// // Non-blocking job queue (try_pop only, no blocking)
// template <typename T>
// class TryQueue {
// public:
//     void push(T j) {
//         std::lock_guard<std::mutex> lock(m_);
//         q_.push(std::move(j));
//     }

//     bool try_pop(T& job) {
//         std::lock_guard<std::mutex> lock(m_);
//         if (q_.empty()) return false;
//         job = std::move(q_.front());
//         q_.pop();
//         return true;
//     }

//     bool empty() const {
//         std::lock_guard<std::mutex> lock(m_);
//         return q_.empty();
//     }

// private:
//     mutable std::mutex m_;
//     std::queue<T> q_;
// };


// // static TryQueue g_job_queue;

// static TryQueue<Job> g_job_queue;


// static void handle_client(int cli) {
//     // greeting + AUTH
//     send_line(cli, "OK memFS ready. Use: AUTH <password>");
//     std::string line;
//     if (!recv_line(cli, line)) { close(cli); return; }

//     std::istringstream aiss(line);
//     std::string cmd; aiss >> cmd;
//     if (cmd != "AUTH") { send_line(cli, "ERR expected: AUTH <password>"); close(cli); return; }
//     std::string password; aiss >> password;
//     if (password.empty()) { send_line(cli, "ERR missing password"); close(cli); return; }

//     MemFS fs;
//     std::string persist_file = "persist/" + password + ".img";
//     if (fs.load(persist_file)) send_line(cli, "OK welcome back");
//     else                       send_line(cli, "OK new user");

//     // command loop
//     // while (true) {
//     //     if (!recv_line(cli, line)) break;
//     //     std::istringstream iss(line);
//     //     std::string c; iss >> c;

//     //     if (c == "CREATE") {
//     //         std::string fn; bool any=false;
//     //         while (iss >> fn) {
//     //             any = true;
//     //             if (fs.create(fn)) send_line(cli, "OK file created: " + fn);
//     //             else               send_line(cli, "ERR file exists: " + fn);
//     //         }
//     //         if (!any) send_line(cli, "ERR usage: CREATE <file1> [file2 ...]");
//     //     }
//     //     else if (c == "WRITE") {
//     //         std::string fn; iss >> fn;
//     //         std::string payload; std::getline(iss, payload);
//     //         if (!payload.empty() && payload[0]==' ') payload.erase(0,1);
//     //         if (fn.empty()) { send_line(cli, "ERR usage: WRITE <file> <text>"); continue; }
//     //         if (fs.write(fn, payload)) send_line(cli, "OK written to " + fn);
//     //         else                       send_line(cli, "ERR no such file: " + fn);
//     //     }
//     //     else if (c == "READ") {
//     //         std::string fn; iss >> fn;
//     //         if (fn.empty()) { send_line(cli, "ERR usage: READ <file>"); continue; }
//     //         auto [ok, data] = fs.read(fn);
//     //         if (ok) send_line(cli, "OK \"" + data + "\"");
//     //         else    send_line(cli, "ERR no such file: " + fn);
//     //     }
//     //     else if (c == "DELETE") {
//     //         std::string fn; iss >> fn;
//     //         if (fn.empty()) { send_line(cli, "ERR usage: DELETE <file>"); continue; }
//     //         if (fs.remove(fn)) send_line(cli, "OK deleted " + fn);
//     //         else               send_line(cli, "ERR no such file: " + fn);
//     //     }
//     //     else if (c == "LS") {
//     //         std::string opt; bool longfmt=false;
//     //         if (iss >> opt) longfmt = (opt=="-l" || opt=="--long");
//     //         auto list = fs.ls(longfmt);
//     //         if (list.empty()) send_line(cli, "(no files)");
//     //         else for (auto &e : list) send_line(cli, e);
//     //     }
//     //     else if (c == "EXIT") {
//     //         std::string opt; iss >> opt;
//     //         if (opt == "--persist") {
//     //             if (fs.save(persist_file)) send_line(cli, "OK persisted, bye");
//     //             else                       send_line(cli, "ERR persist failed, bye");
//     //         } else {
//     //             send_line(cli, "bye");
//     //         }
//     //         break;
//     //     }
//     //     else if (c.empty()) {
//     //         // ignore empty line
//     //     }
//     //     else {
//     //         send_line(cli, "ERR unknown command");
//     //     }
//     // }
//     while (true) {
//     if (!recv_line(cli, line)) break;        // client disconnected

//     // 1) Prepare a Job with this line + context
//     Job j;
//     j.line = line;                           // the raw command line
//     j.fs = &fs;                              // use this client's MemFS instance
//     j.persist_file = persist_file;           // per-user persistence path

//     // 2) Create a promise/future pair and move the promise into the job
//     std::promise<std::vector<std::string>> p;
//     std::future<std::vector<std::string>> f = p.get_future();
//     j.done = std::move(p);                   // move promise into the job

//     // 3) Enqueue the job for workers to process
//     // g_job_queue->push(std::move(j));
//     // g_job_queue.enqueue(std::move(j));
//     g_job_queue.push(std::move(j));




//     // 4) Wait for the worker's replies
//     std::vector<std::string> replies = f.get();

//     // 5) Send each reply line to the client
//     for (size_t i = 0; i < replies.size(); ++i) {
//         send_line(cli, replies[i]);
//     }

//     // 6) If this was an EXIT command, close this client connection
//     //    We check the original line to avoid edge cases.
//     {
//         std::istringstream tmp(line);
//         std::string c0; tmp >> c0;
//         if (c0 == "EXIT") {
//             break;
//         }
//     }
// }



//     close(cli);
// }

// // active client counter
// static std::atomic<int> current_clients{0};


// static std::vector<std::thread> g_workers;  // holds worker threads
// static std::atomic<bool> g_running(true);   // tells workers to keep running



// // Worker thread entry point: keep popping jobs until queue is closed

// // WHY: Execute one command line against a MemFS and return reply lines.
// // NOTE: We detect EXIT here and still return the reply lines ("bye" or "OK persisted, bye").
// //       The client thread will decide to break if the original line started with "EXIT".
// static bool is_valid_filename(const std::string& name) {
//     if (name.empty()) return false;
//     if (name.size() > 255) return false;
//     if (name.find('/') != std::string::npos) return false;
//     if (name == "." || name == "..") return false;
//     if (name.find("..") != std::string::npos) return false;
//     return true;
// }

// static std::vector<std::string>

// execute_command(const std::string& line, MemFS& fs, const std::string& persist_file)
// {
//     std::vector<std::string> out;
//     std::istringstream iss(line);
//     std::string cmd; iss >> cmd;

//     if (cmd == "CREATE") {

//         std::string fn; bool any=false;
//         while (iss >> fn) {
//             if (!is_valid_filename(fn)) { out.push_back("ERR invalid filename: " + fn); continue; }

//             any = true;
//             if (fs.create(fn)) out.push_back("OK file created: " + fn);
//             else               out.push_back("ERR file exists: " + fn);
//         }
//         if (!any) out.push_back("ERR usage: CREATE <file1> [file2 ...]");
//     }
//     else if (cmd == "WRITE") {
//         std::string fn; iss >> fn;
//         std::string payload; std::getline(iss, payload);
//         if (!is_valid_filename(fn)) { out.push_back("ERR invalid filename"); return out; }
// if (payload.size() > g_max_payload) {
//     out.push_back("ERR payload too large");
//     return out;
// }

//         if (!payload.empty() && payload[0]==' ') payload.erase(0,1);
//         if (fn.empty()) out.push_back("ERR usage: WRITE <file> <text>");
//         else if (fs.write(fn, payload)) out.push_back("OK written to " + fn);
//         else out.push_back("ERR no such file: " + fn);
//     }
//     else if (cmd == "READ") {
//         std::string fn; iss >> fn;
//         if (fn.empty()) out.push_back("ERR usage: READ <file>");
//         else {
//             auto result = fs.read(fn);
//             if (result.first) out.push_back("OK \"" + result.second + "\"");
//             else              out.push_back("ERR no such file: " + fn);
//         }
//     }
//     else if (cmd == "DELETE") {
//         std::string fn; iss >> fn;
//         if (!is_valid_filename(fn)) { out.push_back("ERR invalid filename"); return out; }

//         if (fn.empty()) out.push_back("ERR usage: DELETE <file>");
//         else if (fs.remove(fn)) out.push_back("OK deleted " + fn);
//         else out.push_back("ERR no such file: " + fn);
//     }
//     else if (cmd == "LS") {
//         std::string opt; bool longfmt=false;
//         if (iss >> opt) longfmt = (opt=="-l" || opt=="--long");
//         auto list = fs.ls(longfmt);
//         if (list.empty()) out.push_back("(no files)");
//         else out.insert(out.end(), list.begin(), list.end());
//     }
//     else if (cmd == "EXIT") {
//         std::string opt; iss >> opt;
//         if (opt == "--persist") {
//             if (fs.save(persist_file)) out.push_back("OK persisted, bye");
//             else                       out.push_back("ERR persist failed, bye");
//         } else {
//             out.push_back("bye");
//         }
//     }
//     else if (cmd.empty()) {
//         // empty line: return nothing
//     }
//     else {
//         out.push_back("ERR unknown command");
//     }

//     return out;
// }




// void worker_thread() {
//     while (g_running.load()) {
//         Job job;
// if (g_job_queue.try_pop(job)) {
//     std::vector<std::string> replies =
//         execute_command(job.line, *job.fs, job.persist_file);
//     job.done.set_value(replies);
// } else {
//     std::this_thread::yield();
// }

        
//     }
// }

// // void worker_thread() {
// //     // while (g_running.load()) {                      // keep running while server is on
// //     //     Job job;                                    // local Job to receive work
// //     //     if (!g_job_queue->pop(job)) {               // pop blocks; returns false if closed+drained
// //     //         break;                                  // queue is closed and empty -> exit thread
// //     //     }

// //     //     // For NOW we just echo a placeholder result so you can see end-to-end.
// //     //     // In the next step, we will execute the real command here.
// //     //     std::string result = "OK (worker received: " + job.line + ")";

// //     //     job.done.set_value(result);                 // deliver result back to the client thread
// //     // }
// //       while (g_running.load()) {                   // keep running while server is on
// //         Job job;                                 // destination for popped job
// //         // if (!g_job_queue->pop(job)) {            // pop blocks; false => closed and drained
// //         //     break;                               // time to exit worker
// //         // }
// // if (g_job_queue.try_dequeue(job)) {
// //     // Execute job
// //     std::vector<std::string> replies =
// //         execute_command(job.line, *job.fs, job.persist_file);
// //     job.done.set_value(replies);
// // } else {
// //     // No job available, give CPU back
// //     std::this_thread::yield();
// // }


// //         // Execute the command and fulfill the promise with reply lines
// //         std::vector<std::string> replies = execute_command(job.line, *job.fs, job.persist_file);
// //         job.done.set_value(replies);             // hand replies back to client thread
// //     }
    

// // }

// size_t max_payload = 16 * 1024 * 1024;  // 16 MiB default



// int main(int argc, char** argv) {
//     // config: defaults, then parse flags
//     int max_clients = 5;
//     int port = 4000;
//     int workers = 0;  // 0 = direct handling (current behavior). We'll use this in A3.


//     for (int i = 1; i < argc; ++i) {
//         std::string a = argv[i];
//         if (a == "--max-clients" && i + 1 < argc) {
//             max_clients = std::max(1, std::atoi(argv[++i]));
//         } else if (a == "--port" && i + 1 < argc) {
//             port = std::atoi(argv[++i]);
//             if (port <= 0 || port > 65535) port = 4000;
//         } else if (a == "--help" || a == "-h") {
//             std::cout << "Usage: " << argv[0]
//                       << " [--max-clients N] [--port PORT]\n";
//             return 0;
//         }
//         else if (a == "--workers" && i + 1 < argc) {
//     workers = std::max(0, std::atoi(argv[++i]));
// }
// else if (a == "--max-payload" && i + 1 < argc) {
//     long long v = std::atoll(argv[++i]);
//     if (v > 0) max_payload = static_cast<size_t>(v);
// }


//     }
//         // ensure the job queue exists before starting workers
// // g_job_queue = std::make_unique<BlockingQueue<Job>>();  // create the global queue

// if (workers <= 0) {                                    // if not specified, pick a sane default
//     workers = 1;                                       // keep it minimal for now
// }

// g_workers.reserve(static_cast<size_t>(workers));       // reserve space in vector

// for (int i = 0; i < workers; ++i) {                    // start N worker threads
//     g_workers.emplace_back(worker_thread);             // each thread runs worker_thread()
// }



//     // create socket, bind 0.0.0.0:port, listen
//     int srv = socket(AF_INET, SOCK_STREAM, 0);
//     if (srv < 0) { perror("socket"); return 1; }

//     int yes = 1;
//     setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

//     sockaddr_in addr{};
//     addr.sin_family = AF_INET;
//     addr.sin_port   = htons(port);
//     addr.sin_addr.s_addr = htonl(INADDR_ANY); // listen on all interfaces

//     if (bind(srv, (sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
//     if (listen(srv, std::max(1, max_clients)) < 0) { perror("listen"); return 1; }

//     // std::cout << "memfs_server listening on 0.0.0.0:" << port
//     //           << " (max clients = " << max_clients << ")\n";
//     // std::cout << "memfs_server listening on 0.0.0.0:" << port
//     //       << " (max clients = " << max_clients
//     //       << ", workers = " << workers << ")\n";

//     std::cout << "memfs_server listening on 0.0.0.0:" << port
//           << " (max clients = " << max_clients
//           << ", workers = " << workers
//           << ", max-payload = " << max_payload << " bytes)\n";


//     // accept loop: enforce max_clients, each client in a detached thread
//     while (true) {
//         int cli = accept(srv, nullptr, nullptr);
//         if (cli < 0) { perror("accept"); continue; }

//         if (current_clients.load() >= max_clients) {
//             send_line(cli, "ERR server busy (max " + std::to_string(max_clients) + " clients)");
//             close(cli);
//             continue;
//         }

//         current_clients.fetch_add(1);
//         std::thread([cli]() {
//             try { handle_client(cli); } catch (...) {}
//             current_clients.fetch_sub(1);
//         }).detach();
//     }

//     // (unreachable in this minimal version)
//     close(srv);

//     // graceful worker shutdown
//     g_running.store(false);            // tell workers to stop looping
//     // g_job_queue->close();              // unblock any waiting pop() calls

//     for (size_t i = 0; i < g_workers.size(); ++i) {  // join all worker threads
//         if (g_workers[i].joinable()) {
//             g_workers[i].join();
//         }
//     }

//     return 0;
// }


// src/server.cpp
#include "memfs.h"
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <algorithm>
#include <limits>
#include <cstring>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <thread>
#include <atomic>
#include <queue>                 // WHY: FIFO storage
#include <mutex>                 // WHY: mutual exclusion for queue
#include <condition_variable>    // WHY: block/wake consumers (for BlockingQueue, unused now)
#include <future>                // WHY: return results from workers to clients
#include <memory>                // WHY: smart pointers for globals
// #include "concurrentqueue.h"   // NOTE: removed external dependency

// send one line (with trailing \n)
static size_t g_max_payload = 16 * 1024 * 1024; // default

static bool send_line(int fd, const std::string& s) {
    std::string line = s + "\n";
    ssize_t n = send(fd, line.data(), line.size(), 0);
    return n == (ssize_t)line.size();
}

// read one line (accepts \n or \r\n)
static bool recv_line(int fd, std::string& out) {
    out.clear();
    char c;
    while (true) {
        ssize_t n = recv(fd, &c, 1, 0);
        if (n == 0) return false;  // peer closed
        if (n < 0)  return false;  // error
        if (c == '\n') break;
        if (c != '\r') out.push_back(c);
    }
    return true;
}

// WHY: Represents one command to execute and a way to send back the reply(s).
struct Job {
    std::string line;                      // the command line (e.g., "WRITE a hello")
    MemFS* fs;                             // per-connection filesystem to operate on
    std::string persist_file;              // per-user persistence path
    std::promise<std::vector<std::string>> done; // worker fulfills with reply lines
};

// -----------------------------------------------------------------------------
// Old BlockingQueue (kept here in comments for reference)
// -----------------------------------------------------------------------------
/*
template <typename T>
class BlockingQueue {
public:
    void push(T item) {
        std::lock_guard<std::mutex> lk(m_);
        if (closed_) return;
        q_.push(std::move(item));
        cv_.notify_one();
    }

    bool pop(T& out) {
        std::unique_lock<std::mutex> lk(m_);
        cv_.wait(lk, [this]{ return closed_ || !q_.empty(); });
        if (q_.empty()) return false;
        out = std::move(q_.front());
        q_.pop();
        return true;
    }

    void close() {
        std::lock_guard<std::mutex> lk(m_);
        closed_ = true;
        cv_.notify_all();
    }

    bool empty() const {
        std::lock_guard<std::mutex> lk(m_);
        return q_.empty();
    }

private:
    mutable std::mutex m_;
    std::condition_variable cv_;
    std::queue<T> q_;
    bool closed_ = false;
};
*/
// -----------------------------------------------------------------------------


// -----------------------------------------------------------------------------
// Non-blocking job queue (try_pop only, no blocking)
// -----------------------------------------------------------------------------
template <typename T>
class TryQueue {
public:
    void push(T j) {
        std::lock_guard<std::mutex> lock(m_);
        q_.push(std::move(j));
    }

    bool try_pop(T& job) {
        std::lock_guard<std::mutex> lock(m_);
        if (q_.empty()) return false;
        job = std::move(q_.front());
        q_.pop();
        return true;
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(m_);
        return q_.empty();
    }

private:
    mutable std::mutex m_;
    std::queue<T> q_;
};

// Global job queue (non-blocking)
static TryQueue<Job> g_job_queue;

// -----------------------------------------------------------------------------
// Handle client connection
// -----------------------------------------------------------------------------
static void handle_client(int cli) {
    send_line(cli, "OK memFS ready. Use: AUTH <password>");
    std::string line;
    if (!recv_line(cli, line)) { close(cli); return; }

    std::istringstream aiss(line);
    std::string cmd; aiss >> cmd;
    if (cmd != "AUTH") { send_line(cli, "ERR expected: AUTH <password>"); close(cli); return; }
    std::string password; aiss >> password;
    if (password.empty()) { send_line(cli, "ERR missing password"); close(cli); return; }

    MemFS fs;
    std::string persist_file = "persist/" + password + ".img";
    if (fs.load(persist_file)) send_line(cli, "OK welcome back");
    else                       send_line(cli, "OK new user");

    while (true) {
        if (!recv_line(cli, line)) break;  // client disconnected

        // 1) Prepare a Job
        Job j;
        j.line = line;
        j.fs = &fs;
        j.persist_file = persist_file;

        // 2) Promise/future pair
        std::promise<std::vector<std::string>> p;
        std::future<std::vector<std::string>> f = p.get_future();
        j.done = std::move(p);

        // 3) Enqueue job
        g_job_queue.push(std::move(j));

        // 4) Wait for worker’s replies
        std::vector<std::string> replies = f.get();

        // 5) Send replies back
        for (auto &r : replies) send_line(cli, r);

        // 6) EXIT command check
        {
            std::istringstream tmp(line);
            std::string c0; tmp >> c0;
            if (c0 == "EXIT") break;
        }
    }

    close(cli);
}

// -----------------------------------------------------------------------------
// Active client counter
// -----------------------------------------------------------------------------
static std::atomic<int> current_clients{0};
static std::vector<std::thread> g_workers;
static std::atomic<bool> g_running(true);

// -----------------------------------------------------------------------------
// Execute one command
// -----------------------------------------------------------------------------
static bool is_valid_filename(const std::string& name) {
    if (name.empty()) return false;
    if (name.size() > 255) return false;
    if (name.find('/') != std::string::npos) return false;
    if (name == "." || name == "..") return false;
    if (name.find("..") != std::string::npos) return false;
    return true;
}

static std::vector<std::string>
execute_command(const std::string& line, MemFS& fs, const std::string& persist_file) {
    std::vector<std::string> out;
    std::istringstream iss(line);
    std::string cmd; iss >> cmd;

    if (cmd == "CREATE") {
        std::string fn; bool any=false;
        while (iss >> fn) {
            if (!is_valid_filename(fn)) { out.push_back("ERR invalid filename: " + fn); continue; }
            any = true;
            if (fs.create(fn)) out.push_back("OK file created: " + fn);
            else               out.push_back("ERR file exists: " + fn);
        }
        if (!any) out.push_back("ERR usage: CREATE <file1> [file2 ...]");
    }
    else if (cmd == "WRITE") {
        std::string fn; iss >> fn;
        std::string payload; std::getline(iss, payload);
        if (!is_valid_filename(fn)) { out.push_back("ERR invalid filename"); return out; }
        if (payload.size() > g_max_payload) {
            out.push_back("ERR payload too large");
            return out;
        }
        if (!payload.empty() && payload[0]==' ') payload.erase(0,1);
        if (fn.empty()) out.push_back("ERR usage: WRITE <file> <text>");
        else if (fs.write(fn, payload)) out.push_back("OK written to " + fn);
        else out.push_back("ERR no such file: " + fn);
    }
    else if (cmd == "READ") {
        std::string fn; iss >> fn;
        if (fn.empty()) out.push_back("ERR usage: READ <file>");
        else {
            auto result = fs.read(fn);
            if (result.first) out.push_back("OK \"" + result.second + "\"");
            else              out.push_back("ERR no such file: " + fn);
        }
    }
    else if (cmd == "DELETE") {
        std::string fn; iss >> fn;
        if (!is_valid_filename(fn)) { out.push_back("ERR invalid filename"); return out; }
        if (fn.empty()) out.push_back("ERR usage: DELETE <file>");
        else if (fs.remove(fn)) out.push_back("OK deleted " + fn);
        else out.push_back("ERR no such file: " + fn);
    }
    else if (cmd == "LS") {
        std::string opt; bool longfmt=false;
        if (iss >> opt) longfmt = (opt=="-l" || opt=="--long");
        auto list = fs.ls(longfmt);
        if (list.empty()) out.push_back("(no files)");
        else out.insert(out.end(), list.begin(), list.end());
    }
    else if (cmd == "EXIT") {
        std::string opt; iss >> opt;
        if (opt == "--persist") {
            if (fs.save(persist_file)) out.push_back("OK persisted, bye");
            else                       out.push_back("ERR persist failed, bye");
        } else {
            out.push_back("bye");
        }
    }
    else if (!cmd.empty()) {
        out.push_back("ERR unknown command");
    }
    return out;
}

// -----------------------------------------------------------------------------
// Worker thread
// -----------------------------------------------------------------------------
void worker_thread() {
    while (g_running.load()) {
        Job job;
        if (g_job_queue.try_pop(job)) {
            std::vector<std::string> replies =
                execute_command(job.line, *job.fs, job.persist_file);
            job.done.set_value(replies);
        } else {
            std::this_thread::yield();
        }
    }
}

size_t max_payload = 16 * 1024 * 1024;  // 16 MiB default

// -----------------------------------------------------------------------------
// Main
// -----------------------------------------------------------------------------
int main(int argc, char** argv) {
    int max_clients = 5;
    int port = 4000;
    int workers = 0;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--max-clients" && i + 1 < argc) {
            max_clients = std::max(1, std::atoi(argv[++i]));
        } else if (a == "--port" && i + 1 < argc) {
            port = std::atoi(argv[++i]);
            if (port <= 0 || port > 65535) port = 4000;
        } else if (a == "--workers" && i + 1 < argc) {
            workers = std::max(0, std::atoi(argv[++i]));
        } else if (a == "--max-payload" && i + 1 < argc) {
            long long v = std::atoll(argv[++i]);
            if (v > 0) max_payload = static_cast<size_t>(v);
        } else if (a == "--help" || a == "-h") {
            std::cout << "Usage: " << argv[0]
                      << " [--max-clients N] [--port PORT] [--workers N]\n";
            return 0;
        }
    }

    if (workers <= 0) workers = 1;
    g_workers.reserve(static_cast<size_t>(workers));
    for (int i = 0; i < workers; ++i)
        g_workers.emplace_back(worker_thread);

    // create socket
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    if (srv < 0) { perror("socket"); return 1; }

    int yes = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    if (bind(srv, (sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(srv, std::max(1, max_clients)) < 0) { perror("listen"); return 1; }

    std::cout << "memfs_server listening on 0.0.0.0:" << port
              << " (max clients = " << max_clients
              << ", workers = " << workers
              << ", max-payload = " << max_payload << " bytes)\n";

    // accept loop
    while (true) {
        int cli = accept(srv, nullptr, nullptr);
        if (cli < 0) { perror("accept"); continue; }

        if (current_clients.load() >= max_clients) {
            send_line(cli, "ERR server busy (max " + std::to_string(max_clients) + " clients)");
            close(cli);
            continue;
        }

        current_clients.fetch_add(1);
        std::thread([cli]() {
            try { handle_client(cli); } catch (...) {}
            current_clients.fetch_sub(1);
        }).detach();
    }

    close(srv);
    g_running.store(false);

    for (auto &w : g_workers)
        if (w.joinable()) w.join();

    return 0;
}
