#include "server.hpp"
#include <cstdlib>
#include <iostream>
#include <string>

static void usage(const char* name) {
    std::cout
    << "基于 Linux 的多模式 TCP 并发通信服务器（C++）\n\n"
    << "用法:\n"
    << "  " << name << " --mode sync     [--port 9090] [--workers 4] [--delay 0] [--ui]\n"
    << "  " << name << " --mode select   [--port 9090] [--delay 0]\n"
    << "  " << name << " --mode process  [--port 9090] [--workers 4] [--delay 0]\n"
    << "  " << name << " --client HOST  [--port 9090]\n";
}
int main(int argc,char* argv[]) {
    std::string mode, host; int port=9090, workers=4, delay=0; bool ui=false;
    for(int i=1;i<argc;++i) {
        std::string a=argv[i];
        if(a=="--mode" && i+1<argc) mode=argv[++i];
        else if(a=="--client" && i+1<argc){host=argv[++i];mode="client";}
        else if(a=="--port" && i+1<argc) port=std::atoi(argv[++i]);
        else if(a=="--workers" && i+1<argc) workers=std::atoi(argv[++i]);
        else if(a=="--delay" && i+1<argc) delay=std::atoi(argv[++i]);
        else if(a=="--ui") ui=true;
        else if(a=="--help" || a=="-h"){usage(argv[0]);return 0;}
        else {std::cerr<<"未知或缺少参数: "<<a<<"\n";usage(argv[0]);return 2;}
    }
    if(port<1||port>65535||workers<1||workers>64||delay<0||delay>60000){std::cerr<<"参数超出允许范围。\n";return 2;}
    if(mode=="sync") return tcpdemo::run_sync_server(port,workers,delay,ui);
    if(mode=="select") return tcpdemo::run_select_server(port,delay);
    if(mode=="process") return tcpdemo::run_process_server(port,workers,delay);
    if(mode=="client") return tcpdemo::run_client(host.empty()?"127.0.0.1":host,port);
    usage(argv[0]);return 2;
}
