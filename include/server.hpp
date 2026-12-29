#pragma once
#include "common.hpp"
#include <string>

namespace tcpdemo {
int run_sync_server(int port, int workers, int delay_ms, bool ui);
int run_select_server(int port, int delay_ms);
int run_process_server(int port, int workers, int delay_ms);
int run_client(const std::string& host, int port);
}
