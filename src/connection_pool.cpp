#include "connection_pool.hpp"

void ConnectionPool::add(int fd, const std::string& peer) {
    std::lock_guard<std::mutex> lock(mutex_);
    connections_[fd] = peer;
}
void ConnectionPool::remove(int fd) {
    std::lock_guard<std::mutex> lock(mutex_);
    connections_.erase(fd);
}
std::vector<ConnectionPool::Entry> ConnectionPool::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<Entry> result;
    result.reserve(connections_.size());
    for (const auto& item : connections_) result.push_back({item.first, item.second});
    return result;
}
std::size_t ConnectionPool::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return connections_.size();
}
