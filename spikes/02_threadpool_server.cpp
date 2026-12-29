#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <condition_variable>
#include <cstring>
#include <functional>
#include <iostream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

// ======================== 1. 极简固定线程池 ========================
class ThreadPool {
public:
    explicit ThreadPool(size_t thread_count) {
        // 循环创建 thread_count 个工作线程放进 workers_
        // 每个工作线程里写一个死循环：
        //   1. 用 std::unique_lock<std::mutex> 加锁
        //   2. cv_.wait(lock, [this] { return stop_ || !tasks_.empty(); });
        //   3. 如果 stop_ && tasks_.empty()，直接 return 退出线程
        //   4. 取出队头任务（std::move）并 pop
        //   5. 手动 unlock（或用花括号作用域自动解锁）
        //   6. 执行任务 task()
        for(size_t i = 0; i < thread_count; ++i) {
            workers_.emplace_back([this] {
                while(true) {
                    std::function<void()> task;
                    {
                        std::unique_lock<std::mutex> lock(mtx_);
                        cv_.wait(lock, [this]{ return stop_ || !tasks_.empty(); });
                        if(stop_ && tasks_.empty()) {
                            return;
                        }
                        task = std::move(tasks_.front());
                        tasks_.pop();
                    }
                    task();
                }
            });
        }
    }

    ~ThreadPool() {
        
        //   1. 加锁，将 stop_ 设为 true
        //   2. cv_.notify_all() 唤醒所有睡觉的线程
        //   3. 遍历 workers_，如果 joinable() 就 join()
        {
            std::lock_guard<std::mutex> lock(mtx_);
            stop_ = true;
        }
        cv_.notify_all();
        for(auto& worker : workers_) {
            if(worker.joinable()) {
                worker.join();
            }
        }
    }

    // 禁止拷贝，防止重复 join
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void enqueue(std::function<void()> task) {

        //   1. 加锁，如果 stop_ 为 true 直接返回
        //   2. 将 task 放进 tasks_（std::move）
        //   3. 解锁后调用 cv_.notify_one() 唤醒一个工人
        {
            std::unique_lock<std::mutex> lock(mtx_);
            if(stop_) {
                return;
            }
            tasks_.push(std::move(task));
        }
        cv_.notify_one();
    }

private:
    std::vector<std::thread> workers_;
    std::queue<std::function<void()>> tasks_;
    std::mutex mtx_;
    std::condition_variable cv_;
    bool stop_ = false;
};

// ======================== 2. 客户端连接信息与处理函数 ========================
struct ClientInfo {
    sockaddr_in addr{};
    int fd = -1;
};

void handle_client(ClientInfo info) {

    //   1. 打印客户端 IP、端口 和 当前处理它的线程 ID (std::this_thread::get_id())
    //   2. 在 while(true) 外面准备好 std::vector<char> buff(1024)
    //   3. 循环 recv() -> 收到数据就打印并用 send(..., MSG_NOSIGNAL) 原样回发
    //      注意分别处理 len > 0 / len == 0 / len < 0
    //   4. 退出循环后 close(info.fd)
    char ip[INET_ADDRSTRLEN]{};
    inet_ntop(AF_INET, &info.addr.sin_addr.s_addr,ip, sizeof(ip));
    std::cout<< "客户端IP: " << ip
        << " ,端口: " << ntohs(info.addr.sin_port)
        <<", 当前处理的线程ID: " << std::this_thread::get_id() << std ::endl;
    
    std::vector<char> buff(1024);

    while(true) {
        int len = recv(info.fd, buff.data(), buff.size() - 1, 0);
        if(len > 0) {
            buff[len] = '\0';
            std::cout<< "客户端发送： " << buff.data() << std::endl;
            send(info.fd, buff.data(), len, MSG_NOSIGNAL);
        }
        else if(len == 0) {
            std::cout<< "客户端断开了连接" <<std::endl;
            break; 
        }
        else {
            perror("recv");
            break;
        }
        
    }

    close(info.fd);
}

// ======================== 3. 主线程（只负责 accept 接单） ========================
int main() {

    // 1: socket() 创建监听套接字 lfd
    int lfd = socket(AF_INET, SOCK_STREAM, 0);
    if(lfd == -1) {
        perror("socket");
        return 1;
    }
    //  2: setsockopt() 开启 SO_REUSEADDR 端口复用
    int opt = 1;  // 1 表示开启，0 表示关闭
    if (setsockopt(lfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
        perror("setsockopt");
        close(lfd);
        return 1;
    }    
    //  3: bind() 绑定 htonl(INADDR_ANY) + htons(10000)
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(10000);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    int ret = bind(lfd, reinterpret_cast<sockaddr*> (&addr), sizeof(addr));
    if(ret == -1) {
        perror("bind");
        close(lfd);
        return 1;
    }
    //  4: listen(lfd, 128)
    ret = listen(lfd, 128);
    if(ret == -1) {
        perror("listen");
        close(lfd);
        return 1;
    }
    //  5: 创建线程池，例如 ThreadPool pool(4);
    ThreadPool pool(2);
    //  6: 主循环 accept() 接单

    while (true) {
        sockaddr_in cliaddr{};
        socklen_t clilen = sizeof(cliaddr);
        int cfd = accept(lfd, reinterpret_cast<sockaddr*>(&cliaddr), &clilen);
        if (cfd == -1) {
            perror("accept");
            continue;
        }

        ClientInfo info{cliaddr, cfd};
        //  7: pool.enqueue([info] { handle_client(info); });
        pool.enqueue([info] { handle_client(info); });
    }

    close(lfd);
    return 0;
}