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
        // TODO: 循环创建 thread_count 个工作线程放进 workers_
        // 每个工作线程里写一个死循环：
        //   1. 用 std::unique_lock<std::mutex> 加锁
        //   2. cv_.wait(lock, [this] { return stop_ || !tasks_.empty(); });
        //   3. 如果 stop_ && tasks_.empty()，直接 return 退出线程
        //   4. 取出队头任务（std::move）并 pop
        //   5. 手动 unlock（或用花括号作用域自动解锁）
        //   6. 执行任务 task()
    }

    ~ThreadPool() {
        // TODO:
        //   1. 加锁，将 stop_ 设为 true
        //   2. cv_.notify_all() 唤醒所有睡觉的线程
        //   3. 遍历 workers_，如果 joinable() 就 join()
    }

    // 禁止拷贝，防止重复 join
    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    void enqueue(std::function<void()> task) {
        // TODO:
        //   1. 加锁，如果 stop_ 为 true 直接返回
        //   2. 将 task 放进 tasks_（std::move）
        //   3. 解锁后调用 cv_.notify_one() 唤醒一个工人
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
    // TODO:
    //   1. 打印客户端 IP、端口 和 当前处理它的线程 ID (std::this_thread::get_id())
    //   2. 在 while(true) 外面准备好 std::vector<char> buff(1024)
    //   3. 循环 recv() -> 收到数据就打印并用 send(..., MSG_NOSIGNAL) 原样回发
    //      注意分别处理 len > 0 / len == 0 / len < 0
    //   4. 退出循环后 close(info.fd)
}

// ======================== 3. 主线程（只负责 accept 接单） ========================
int main() {
    // TODO 1: socket() 创建监听套接字 lfd

    // TODO 2: setsockopt() 开启 SO_REUSEADDR 端口复用

    // TODO 3: bind() 绑定 htonl(INADDR_ANY) + htons(10000)

    // TODO 4: listen(lfd, 128)

    // TODO 5: 创建线程池，例如 ThreadPool pool(4);

    // TODO 6: 主循环 accept() 接单
    while (true) {
        sockaddr_in cliaddr{};
        socklen_t clilen = sizeof(cliaddr);
        int cfd = accept(lfd, reinterpret_cast<sockaddr*>(&cliaddr), &clilen);
        if (cfd == -1) {
            perror("accept");
            continue;
        }

        ClientInfo info{cliaddr, cfd};
        // TODO 7: pool.enqueue([info] { handle_client(info); });
    }

    close(lfd);
    return 0;
}