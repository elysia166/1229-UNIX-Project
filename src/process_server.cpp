#include "server.hpp"
#include <arpa/inet.h>
#include <array>
#include <thread>
#include <string>
#include <chrono>
#include <csignal>
#include <cstring>
#include <iostream>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/un.h>
#include <unistd.h>
#include <vector>
#include <cerrno>

namespace {
volatile sig_atomic_t stopping = 0;
void on_signal(int) { stopping = 1; }
void install_stop_handlers() {
    struct sigaction sa{}; sa.sa_handler = on_signal; sigemptyset(&sa.sa_mask); sa.sa_flags = 0;
    sigaction(SIGINT, &sa, nullptr); sigaction(SIGTERM, &sa, nullptr);
}
int listener_for(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int yes=1; setsockopt(fd,SOL_SOCKET,SO_REUSEADDR,&yes,sizeof(yes));
    sockaddr_in a{}; a.sin_family=AF_INET; a.sin_addr.s_addr=htonl(INADDR_ANY); a.sin_port=htons(port);
    if (bind(fd,reinterpret_cast<sockaddr*>(&a),sizeof(a))<0 || listen(fd,128)<0) { perror("bind/listen"); close(fd); return -1; }
    return fd;
}
bool send_fd(int sock, int fd) {
    char data='F'; iovec io{&data,1};
    char control[CMSG_SPACE(sizeof(int))]{};
    msghdr msg{}; msg.msg_iov=&io; msg.msg_iovlen=1; msg.msg_control=control; msg.msg_controllen=sizeof(control);
    cmsghdr* c=CMSG_FIRSTHDR(&msg); c->cmsg_level=SOL_SOCKET; c->cmsg_type=SCM_RIGHTS; c->cmsg_len=CMSG_LEN(sizeof(int));
    std::memcpy(CMSG_DATA(c),&fd,sizeof(fd));
    return sendmsg(sock,&msg,0)==1;
}
int receive_fd(int sock) {
    char data; iovec io{&data,1}; char control[CMSG_SPACE(sizeof(int))]{};
    msghdr msg{}; msg.msg_iov=&io; msg.msg_iovlen=1; msg.msg_control=control; msg.msg_controllen=sizeof(control);
    if (recvmsg(sock,&msg,0)<=0) return -1;
    if (data == 'Q') return -1;
    cmsghdr* c=CMSG_FIRSTHDR(&msg); if (!c) return -1;
    int fd=-1; std::memcpy(&fd,CMSG_DATA(c),sizeof(fd)); return fd;
}
void worker_loop(int channel, int delay_ms) {
    for (;;) {
        int fd=receive_fd(channel); if(fd<0) break;
        char buf[4096];
        for (;;) {
            ssize_t n=recv(fd,buf,sizeof(buf),0);
            if(n<=0) break;
            if(delay_ms>0) std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
            std::string out="进程池回显："; out.append(buf,static_cast<std::size_t>(n));
            std::size_t off=0; while(off<out.size()) { ssize_t m=send(fd,out.data()+off,out.size()-off,MSG_NOSIGNAL); if(m<=0){off=out.size();break;} off+=static_cast<std::size_t>(m); }
        }
        close(fd);
    }
}
}
namespace tcpdemo {
int run_process_server(int port, int workers, int delay_ms) {
    stopping=0; install_stop_handlers();
    int listener=listener_for(port); if(listener<0){perror("socket");return 1;}
    std::vector<std::array<int,2>> channels(static_cast<std::size_t>(workers));
    std::vector<pid_t> pids;
    for(int i=0;i<workers;++i) {
        if(socketpair(AF_UNIX,SOCK_DGRAM,0,channels[i].data())<0){perror("socketpair");return 1;}
        pid_t pid=fork();
        if(pid==0) {
            close(listener);
            for(int j=0;j<=i;++j) close(channels[j][0]);
            for(int j=0;j<i;++j) close(channels[j][1]);
            worker_loop(channels[i][1],delay_ms);
            close(channels[i][1]); _exit(0);
        }
        if(pid<0){perror("fork");return 1;}
        close(channels[i][1]); pids.push_back(pid);
    }
    std::cout<<"固定进程池服务器已启动，端口 "<<port<<"，子进程 "<<workers<<"。Ctrl+C 停止。\n";
    std::size_t next=0;
    while(!stopping) {
        sockaddr_in peer{}; socklen_t len=sizeof(peer);
        int c=accept(listener,reinterpret_cast<sockaddr*>(&peer),&len);
        if(c<0){if(errno==EINTR)continue; if(stopping)break; perror("accept");continue;}
        if(!send_fd(channels[next][0],c)) std::cerr<<"分发客户端连接失败\n";
        close(c); next=(next+1)%channels.size();
    }
    close(listener);
    for(auto& ch:channels) { char quit='Q'; (void)send(ch[0], &quit, 1, 0); close(ch[0]); }
    for(pid_t p:pids) waitpid(p,nullptr,0);
    std::cout<<"进程池服务器已停止。\n"; return 0;
}
}
