#pragma once

#include <atomic>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace minimq
{
    class EventLoop;
    class TcpConnection : public std::enable_shared_from_this<TcpConnection>
    {
    public:
        using ptr = std::shared_ptr<TcpConnection>;
        using MessageCallback = std::function<void(const ptr&, std::string&)>;
        using StateCallback = std::function<void(const ptr&)>;

        ~TcpConnection();
        bool connected() const { return _connected.load(); }
        void send(std::string data);
        void shutdown();

    private:
        friend class EventLoop;
        TcpConnection(const std::shared_ptr<EventLoop>& loop, int fd, uint64_t id,
                      MessageCallback message, StateCallback state);
        void handleEvent(uint32_t events);
        void flush();
        void closeInLoop();

        std::weak_ptr<EventLoop> _loop;
        int _fd;
        uint64_t _id;
        MessageCallback _message;
        StateCallback _state;
        std::atomic<bool> _connected{true};
        std::string _input;
        std::deque<std::string> _output;
        size_t _offset = 0;
    };

    class EventLoop : public std::enable_shared_from_this<EventLoop>
    {
    public:
        EventLoop();
        ~EventLoop();
        void loop();
        void stop();
        void listen(int port, TcpConnection::MessageCallback message, TcpConnection::StateCallback state);
        TcpConnection::ptr connect(const std::string& ip, int port, TcpConnection::MessageCallback message,
                                   TcpConnection::StateCallback state);
        void disconnect(const TcpConnection::ptr& conn);

    private:
        friend class TcpConnection;
        void post(std::function<void()> task);
        void runTasks();
        void watch(int operation, int fd, uint64_t id, uint32_t events);
        TcpConnection::ptr attach(int fd, TcpConnection::MessageCallback message, TcpConnection::StateCallback state);

        int _pollfd;
        int _wakefd;
        int _listener = -1;
        bool _stopped = false;
        uint64_t _next_id = 2;
        std::mutex _mutex;
        std::vector<std::function<void()>> _tasks;
        std::unordered_map<uint64_t, TcpConnection::ptr> _connections;
        std::function<void()> _accept;
    };
}
