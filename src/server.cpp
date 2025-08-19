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

static bool send_line(int fd, const std::string& s) {

    std::string line = s + "\n";
    // add newline to the end of the line
    ssize_t n = send(fd, line.data(), line.size(), 0);
    // send data to the socket
    // Helper function to send one line (with \n) to a client socket.
    return n == (ssize_t)line.size();
    // return true if all data was sent successfully
    // return false if there was an error or connection closed
}


static bool recv_line(int fd, std::string& out) {
    out.clear();
    char c;
    while (true) {
        ssize_t n = recv(fd, &c, 1, 0);
        // recive one byte from the socket at a time
        if (n == 0) return false;              // connection closed
        if (n < 0) return false;               // error
        if (c == '\n') break;
        if (c != '\r') out.push_back(c);
        // ignore CR to accept both \n and \r\n
    }
    return true;
}

int main(int argc,char **argv) {

    // ---- listen on 127.0.0.1:4000 ----
    int max_clients = 5;   // default
    int port = 4000;       // default
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--max-clients" && i + 1 < argc) {
            max_clients = std::max(1, std::atoi(argv[++i]));
        } else if (a == "--port" && i + 1 < argc) {
            port = std::atoi(argv[++i]);
            if (port <= 0 || port > 65535) port = 4000;
        } else if (a == "--help" || a == "-h") {
            std::cout << "Usage: " << argv[0]
                    << " [--max-clients N] [--port PORT]\n";
            return 0;
        }
        }
    int srv = socket(AF_INET, SOCK_STREAM, 0);
    // create a TCP socket

    if (srv < 0) { perror("socket"); return 1; }
    // check if socket was created successfully

    int yes = 1;
    // allow reuse of the address
    // this allows us to restart the server without waiting for the socket to be released
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
// 
    sockaddr_in addr{}; addr.sin_family = AF_INET;
    // set address family to IPv4
    addr.sin_port = htons(port);
    // set port to 4000
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK); // 127.0.0.1
    // erver is currently listening on localhost only

    if (bind(srv, (sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    if (listen(srv, 1) < 0) { perror("listen"); return 1; }
    // bind the socket to the address and port
    // listen for incoming connections, with a backlog of 1 (only one client at a

    // std::cout << "memfs_server: listening on 127.0.0.1:4000 (single client)\n";
    std::cout << "memfs_server listening on 0.0.0.0:" << port
          << " (single client for now, limit set to " << max_clients << ")\n";


    // ---- accept one client ----
    int cli = accept(srv, nullptr, nullptr);
    if (cli < 0) { perror("accept"); return 1; }
/*
Blocks until a client connects.

Returns a new socket (cli) dedicated to talking with that client.

The listening socket srv stays open in case you want more clients (but here you only use one).

*/

    // ---- protocol: first line must be AUTH <password> ----
    send_line(cli, "OK memFS ready. Use: AUTH <password>");
    // send welcome message to the client
    std::string line;
    if (!recv_line(cli, line)) { close(cli); close(srv); return 0; }
    // receive first line from the client
    {
        std::istringstream iss(line);
        std::string cmd; iss >> cmd;
        if (cmd != "AUTH") {
            send_line(cli, "ERR expected: AUTH <password>");
            close(cli); close(srv); return 0;
            // if the first line is not AUTH, send error and exit
        }
    }
    std::string password = line.substr(line.find(' ') == std::string::npos ? line.size() : line.find(' ') + 1);
    if (password.empty()) {
        send_line(cli, "ERR missing password");
        close(cli); close(srv); return 0;
    }
    // extract password from the line
    // if password is empty, send error and exit

    MemFS fs;
    std::string persist_file = "persist/" + password + ".img";
    if (fs.load(persist_file)) send_line(cli, "OK welcome back");
    else send_line(cli, "OK new user");
    // try to load filesystem from the file
    // if it exists, send welcome back message
    // if it does not exist, send welcome new user message

    // ---- command loop ----
    while (true) {
        if (!recv_line(cli, line)) break;       // client disconnected
        std::istringstream iss(line);
        std::string cmd; iss >> cmd;

        if (cmd == "CREATE") {
            std::string fn; bool any=false;
            while (iss >> fn) {
                any = true;
                if (fs.create(fn)) send_line(cli, "OK file created: " + fn);
                else               send_line(cli, "ERR file exists: " + fn);
            }
            if (!any) send_line(cli, "ERR usage: CREATE <file1> [file2...]");
        }
        else if (cmd == "WRITE") {
            std::string fn; iss >> fn;
            std::string payload; std::getline(iss, payload);
            if (!payload.empty() && payload[0]==' ') payload.erase(0,1);
            if (fn.empty()) { send_line(cli, "ERR usage: WRITE <file> <text>"); continue; }
            if (fs.write(fn, payload)) send_line(cli, "OK written to " + fn);
            else                       send_line(cli, "ERR no such file: " + fn);
        }
        else if (cmd == "READ") {
            std::string fn; iss >> fn;
            if (fn.empty()) { send_line(cli, "ERR usage: READ <file>"); continue; }
            auto [ok, data] = fs.read(fn);
            if (ok) send_line(cli, "OK \"" + data + "\"");
            else    send_line(cli, "ERR no such file: " + fn);
        }
        else if (cmd == "DELETE") {
            std::string fn; iss >> fn;
            if (fn.empty()) { send_line(cli, "ERR usage: DELETE <file>"); continue; }
            if (fs.remove(fn)) send_line(cli, "OK deleted " + fn);
            else               send_line(cli, "ERR no such file: " + fn);
        }
        else if (cmd == "LS") {
            std::string opt; bool longfmt=false;
            if (iss >> opt) longfmt = (opt=="-l" || opt=="--long");
            auto list = fs.ls(longfmt);
            if (list.empty()) send_line(cli, "(no files)");
            else for (auto &e : list) send_line(cli, e);
        }
        else if (cmd == "EXIT") {
            std::string opt; iss >> opt;
            if (opt == "--persist") {
                if (fs.save(persist_file)) send_line(cli, "OK persisted, bye");
                else                       send_line(cli, "ERR persist failed, bye");
            } else {
                send_line(cli, "bye");
            }
            break;
        }
        else if (cmd.empty()) {
            // ignore empty lines
        }
        else {
            send_line(cli, "ERR unknown command");
        }
    }

    close(cli);
    close(srv);
    return 0;
}
