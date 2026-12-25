#include <iostream>
#include <cerrno>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <vector>
#include <string>

int main()
{
    //1.创建通信套接字
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if(fd == -1)
    {
        perror("socket");
        return 1;
    }

    //2.连接服务器
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(10000);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr.s_addr);
    int ret = connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    if(ret == -1)
    {
        perror("connect");
        return 1;
    }

    //3.和客户端通信
    std::vector<char> buff(1024);
    int number = 0;
    while(true)
    {
        std::string msg = "hello, world, " + std::to_string(number++) + "...\n";

        ssize_t sent = send(fd, msg.data(), msg.size(),  0);
        if(sent == -1)
        {
            perror("send");
            break;
        }

        ssize_t len = recv(fd, buff.data(), buff.size() - 1, 0);
        if(len > 0)
        {
            buff[len] = '\0';
            std::cout << "服务端say:" << buff.data() << std::endl;
        }
        else if(len == 0)
        {
            std::cout << "服务端断开了连接...\n" << std::endl;
            break;
        }
        else
        {
            perror("recv");
            break;
        }
        sleep(1);
    }
    close(fd);
    
    return 0;
}