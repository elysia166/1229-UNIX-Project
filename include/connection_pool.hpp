#pragma once
#include <mutex>
#include <unordered_map>
#include <string>
#include <vector>

class ConnectionPool {
public:
    struct Entry { int fd; std::string peer; };
    void add(int fd, const std::string& peer);
    void remove(int fd);
    std::vector<Entry> snapshot() const;
    std::size_t size() const;
private:
    mutable std::mutex mutex_;
    std::unordered_map<int, std::string> connections_;
};
