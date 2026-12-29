#include "server.hpp"
#include <arpa/inet.h>
#include <iostream>
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>

namespace tcpdemo {
int run_client(const std::string& host, int port) {
    addrinfo hints{}; hints.ai_family=AF_UNSPEC; hints.ai_socktype=SOCK_STREAM;
    addrinfo* result=nullptr; std::string service=std::to_string(port);
    int rc=getaddrinfo(host.c_str(),service.c_str(),&hints,&result);
    if(rc!=0){std::cerr<<"地址解析失败: "<<gai_strerror(rc)<<"\n";return 1;}
    int fd=-1;
    for(addrinfo* p=result;p;p=p->ai_next){fd=socket(p->ai_family,p->ai_socktype,p->ai_protocol);if(fd<0)continue;if(connect(fd,p->ai_addr,p->ai_addrlen)==0)break;close(fd);fd=-1;}
    freeaddrinfo(result);
    if(fd<0){perror("connect");return 1;}
    std::cout<<"已连接 "<<host<<":"<<port<<"。输入内容回车发送，输入 /quit 退出。\n";
    std::string line; char buf[4096];
    while(std::getline(std::cin,line)){
        if(line=="/quit")break;
        line.push_back('\n');
        std::size_t off=0;while(off<line.size()){ssize_t n=send(fd,line.data()+off,line.size()-off,0);if(n<=0){perror("send");close(fd);return 1;}off+=static_cast<std::size_t>(n);}
        ssize_t n=recv(fd,buf,sizeof(buf)-1,0);if(n<=0){std::cout<<"服务器已断开。\n";break;}buf[n]='\0';std::cout<<buf;
    }
    close(fd);return 0;
}
}
