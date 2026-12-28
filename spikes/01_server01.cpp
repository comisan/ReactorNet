#include <iostream>
#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <vector>
#include <string>
#include <pthread.h>
#include <vector>


void* working(void* arg);

struct SockInfo {
    struct sockaddr_in addr{};
    int fd = -1;
    
};

std:: vector<SockInfo> infos(512);


int main()
{
    //1.创建监听套接字
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if(lfd == -1)
    {
        perror("socket");
        return 1;
    }

    //2.绑定本地ip端口
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(10000);
    addr.sin_addr.s_addr = htons(INADDR_ANY);
    // inet_pton(AF_INET, "172.18.165.138", &addr.sin_addr.s_addr);
    int ret = bind(lfd,reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if(ret == -1)
    {
        perror("bind");
        return 1;
    }

    //3.设置监听
    ret = listen(lfd, 128);
    if(ret == -1)
    {
        perror("listen");
        return 1;
    }

    //4.阻塞等待接受客户端连接

    socklen_t clilen = sizeof(sockaddr_in);

    while(1){
        SockInfo* pinfo{};
        for(int i = 0; i < 512; ++i) {
            if(infos[i].fd == -1) {
                pinfo = &infos[i];
                break;
            }
        }
        
        int cfd = accept(lfd, reinterpret_cast<sockaddr*>(&pinfo->addr), &clilen);
        pinfo->fd = cfd;
        if(cfd == -1)
        {
            perror("accept");
            break;
        }


        pthread_t tid;
        pthread_create(&tid, nullptr, working, pinfo);
        pthread_detach(tid);

    }

    return 0;

}

void* working(void* arg){

    SockInfo* pinfo = static_cast<SockInfo*> (arg);

    //打印客户端地址端口
    char ip[INET_ADDRSTRLEN]{};
    inet_ntop(AF_INET, &pinfo->addr.sin_addr.s_addr, ip, sizeof(ip));
    std::cout << "客户端ip地址:" << ip << ",端口： " << ntohs(pinfo->addr.sin_port) << std::endl;

    //5.和客户端通信
    while(true)
    {
        std::vector<char> buff(1024);
        int len = recv(pinfo->fd, buff.data(), buff.size() - 1, 0);
        if(len > 0)
        {
            buff[len] = '\0';
            std::cout << "客户端say:" << buff.data() << std::endl;
            write(pinfo->fd, buff.data(), len);
        }
        else if(len == 0)
        {
            std::cout << "客户端断开了连接...\n" << std::endl;
            break;
        }
        else
        {
            perror("recv");
            break;
        }
    }

    close(pinfo->fd);
    pinfo->fd = -1;

    return nullptr;


}