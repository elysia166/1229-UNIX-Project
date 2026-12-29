#pragma once
#include <atomic>
#include <cstdint>
#include <string>

namespace tcpdemo {
struct ServerStats {
    std::atomic<int> active_connections{0};
    std::atomic<unsigned long long> total_connections{0};
    std::atomic<unsigned long long> total_messages{0};
    std::atomic<bool> running{true};
};
constexpr int kDefaultPort = 9090;
constexpr int kBacklog = 128;
constexpr std::size_t kBufferSize = 4096;
}
