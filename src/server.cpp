#include "server.hpp"
#include "thread_pool.hpp"
#include "connection_pool.hpp"
#include <arpa/inet.h>
#include <chrono>
#include <csignal>
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#include <thread>
#include <atomic>
#include <mutex>
#ifdef USE_NCURSES
#include <ncurses.h>
#endif

namespace {
using namespace tcpdemo;
std::atomic<bool> stop_requested{false};
void signal_handler(int) { stop_requested = true; }
void install_stop_handlers() {
    struct sigaction sa{}; sa.sa_handler = signal_handler; sigemptyset(&sa.sa_mask); sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr); sigaction(SIGTERM, &sa, nullptr);
}

int make_listener(int port) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return -1; }
    int yes = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(port));
    if (bind(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 ||
        listen(fd, kBacklog) < 0) {
        perror("bind/listen"); close(fd); return -1;
    }
    return fd;
}
std::string peer_name(const sockaddr_in& peer) {
    char ip[INET_ADDRSTRLEN]{};
    inet_ntop(AF_INET, &peer.sin_addr, ip, sizeof(ip));
    return std::string(ip) + ":" + std::to_string(ntohs(peer.sin_port));
}
void serve_client(int fd, std::string peer, int delay_ms,
                  ConnectionPool* pool, ServerStats* stats) {
    char buffer[kBufferSize];
    timeval timeout{}; timeout.tv_sec = 60;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    while (!stop_requested.load()) {
        ssize_t n = recv(fd, buffer, sizeof(buffer), 0);
        if (n == 0) break;
        if (n < 0) {
            if (errno == EINTR) continue;
            break; // 60 秒无数据视为心跳/空闲超时
        }
        if (delay_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
        std::string reply = "服务器回显[" + peer + "]：";
        reply.append(buffer, static_cast<std::size_t>(n));
        std::size_t sent = 0;
        while (sent < reply.size()) {
            ssize_t m = send(fd, reply.data() + sent, reply.size() - sent, MSG_NOSIGNAL);
            if (m <= 0) { sent = reply.size(); break; }
            sent += static_cast<std::size_t>(m);
        }
        ++stats->total_messages;
    }
    close(fd);
    pool->remove(fd);
    --stats->active_connections;
}
}

namespace tcpdemo {
int run_sync_server(int port, int workers, int delay_ms, bool ui) {
    stop_requested = false;
    install_stop_handlers();
    int listener = make_listener(port);
    if (listener < 0) return 1;
    ThreadPool pool_threads(static_cast<std::size_t>(workers));
    ConnectionPool connections;
    ServerStats stats;
#ifdef USE_NCURSES
    std::thread ui_thread;
    if (ui) {
        ui_thread = std::thread([&] {
            initscr(); cbreak(); noecho(); nodelay(stdscr, TRUE);
            while (stats.running && !stop_requested) {
                erase();
                mvprintw(0, 0, "Multi-mode TCP Server - Thread Pool Mode");
                mvprintw(2, 0, "Listening Port: %d", port);
                mvprintw(3, 0, "Active Connections: %d", stats.active_connections.load());
                mvprintw(4, 0, "Total Connections: %llu", stats.total_connections.load());
                mvprintw(5, 0, "Messages Processed: %llu", stats.total_messages.load());
                mvprintw(7, 0, "Press Ctrl+C to stop the server");
                refresh();
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
            }
            endwin();
        });
    }
#else
    if (ui) std::cerr << "本次编译未启用 ncurses，请安装 libncurses-dev 后重新 make。\n";
#endif
    std::cout << "线程池同步服务器已启动，端口 " << port
              << "，工作线程 " << workers << "。Ctrl+C 停止。\n";
    while (!stop_requested) {
        sockaddr_in peer{}; socklen_t len = sizeof(peer);
        int client = accept(listener, reinterpret_cast<sockaddr*>(&peer), &len);
        if (client < 0) {
            if (errno == EINTR) continue;
            if (stop_requested) break;
            perror("accept"); continue;
        }
        std::string name = peer_name(peer);
        connections.add(client, name);
        ++stats.active_connections; ++stats.total_connections;
        try {
            pool_threads.enqueue([client, name, delay_ms, &connections, &stats] {
                serve_client(client, name, delay_ms, &connections, &stats);
            });
        } catch (...) { close(client); connections.remove(client); --stats.active_connections; }
    }
    for (const auto& entry : connections.snapshot()) shutdown(entry.fd, SHUT_RDWR);
    close(listener);
    stats.running = false;
#ifdef USE_NCURSES
    if (ui_thread.joinable()) ui_thread.join();
#endif
    std::cout << "\n服务器已停止。\n";
    return 0;
}

int run_select_server(int port, int delay_ms) {
    stop_requested = false;
    install_stop_handlers();
    int listener = make_listener(port);
    if (listener < 0) return 1;
    fd_set master, readfds; FD_ZERO(&master); FD_SET(listener, &master);
    int maxfd = listener;
    std::cout << "select 多路复用服务器已启动，端口 " << port << "。Ctrl+C 停止。\n";
    while (!stop_requested) {
        readfds = master;
        timeval tv{1, 0};
        int ready = select(maxfd + 1, &readfds, nullptr, nullptr, &tv);
        if (ready < 0) { if (errno == EINTR) continue; perror("select"); break; }
        if (ready == 0) continue;
        for (int fd = 0; fd <= maxfd; ++fd) {
            if (!FD_ISSET(fd, &readfds)) continue;
            if (fd == listener) {
                sockaddr_in peer{}; socklen_t len = sizeof(peer);
                int c = accept(listener, reinterpret_cast<sockaddr*>(&peer), &len);
                if (c >= 0) {
                    if (c >= FD_SETSIZE) { close(c); continue; }
                    FD_SET(c, &master); if (c > maxfd) maxfd = c;
                    std::cout << "新连接: " << peer_name(peer) << "\n";
                }
            } else {
                char buf[kBufferSize];
                ssize_t n = recv(fd, buf, sizeof(buf), 0);
                if (n <= 0) { close(fd); FD_CLR(fd, &master); }
                else {
                    if (delay_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
                    std::string out = "select 回显："; out.append(buf, static_cast<std::size_t>(n));
                    if (send(fd, out.data(), out.size(), MSG_NOSIGNAL) < 0) {
                        close(fd); FD_CLR(fd, &master);
                    }
                }
            }
        }
    }
    for (int fd = 0; fd <= maxfd; ++fd) if (FD_ISSET(fd, &master)) close(fd);
    std::cout << "select 服务器已停止。\n";
    return 0;
}
}
