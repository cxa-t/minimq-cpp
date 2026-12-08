#include "mq_network.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <chrono>
#include <cerrno>
#include <fcntl.h>
#include <future>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/socket.h>
#include <system_error>
#include <unistd.h>

namespace minimq
{
    namespace
    {
        thread_local EventLoop* currentLoop = nullptr;

        int checked(int result, const char* operation)
        {
            if (result < 0)
                throw std::system_error(errno, std::generic_category(), operation);
            return result;
        }

        sockaddr_in address(const std::string& ip, int port)
        {
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            if (port < 0 || port > 65535 || inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) != 1)
                throw std::invalid_argument("invalid IPv4 address or port");
            addr.sin_port = htons(port);
            return addr;
        }
    }

    EventLoop::EventLoop()
        : _pollfd(checked(epoll_create1(EPOLL_CLOEXEC), "epoll_create1")),
          _wakefd(eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK))
    {
        try
        {
            checked(_wakefd, "eventfd");
            watch(EPOLL_CTL_ADD, _wakefd, 0, EPOLLIN);
        }
        catch (...)
        {
            if (_wakefd >= 0) close(_wakefd);
            close(_pollfd);
            throw;
        }
    }

    EventLoop::~EventLoop()
    {
        if (_listener >= 0) close(_listener);
        close(_wakefd);
        close(_pollfd);
    }

    void EventLoop::watch(int operation, int fd, uint64_t id, uint32_t events)
    {
        epoll_event event{};
        event.events = events;
        event.data.u64 = id;
        checked(epoll_ctl(_pollfd, operation, fd, &event), "epoll_ctl");
    }

    void EventLoop::post(std::function<void()> task)
    {
        if (currentLoop == this)
        {
            task();
            return;
        }
        {
            std::lock_guard<std::mutex> lock(_mutex);
            _tasks.push_back(std::move(task));
        }
        uint64_t one = 1;
        ssize_t n;
        do { n = write(_wakefd, &one, sizeof(one)); } while (n < 0 && errno == EINTR);
        if (n < 0 && errno != EAGAIN) checked(-1, "eventfd write");
    }

    void EventLoop::runTasks()
    {
        uint64_t count;
        while (read(_wakefd, &count, sizeof(count)) < 0 && errno == EINTR) {}
        std::vector<std::function<void()>> tasks;
        {
            std::lock_guard<std::mutex> lock(_mutex);
            tasks.swap(_tasks);
        }
        for (auto& task : tasks) task();
    }

    void EventLoop::loop()
    {
        currentLoop = this;
        epoll_event events[64];
        while (!_stopped)
        {
            int n = epoll_wait(_pollfd, events, 64, -1);
            if (n < 0 && errno == EINTR) continue;
            checked(n, "epoll_wait");
            for (int i = 0; i < n; ++i)
            {
                uint64_t id = events[i].data.u64;
                if (id == 0) runTasks();
                else if (id == 1) _accept();
                else
                {
                    auto it = _connections.find(id);
                    if (it == _connections.end()) continue;
                    auto conn = it->second; // A callback may erase the connection.
                    conn->handleEvent(events[i].events);
                }
            }
        }
        currentLoop = nullptr;
    }

    void EventLoop::stop()
    {
        post([this] { _stopped = true; });
    }

    TcpConnection::ptr EventLoop::attach(int fd, TcpConnection::MessageCallback message,
                                         TcpConnection::StateCallback state)
    {
        uint64_t id = _next_id++;
        TcpConnection::ptr conn(new TcpConnection(shared_from_this(), fd, id, std::move(message), std::move(state)));
        watch(EPOLL_CTL_ADD, fd, id, EPOLLIN);
        _connections.emplace(id, conn);
        if (conn->_state) conn->_state(conn);
        return conn;
    }

    void EventLoop::listen(int port, TcpConnection::MessageCallback message, TcpConnection::StateCallback state)
    {
        auto addr = address("0.0.0.0", port);
        _listener = checked(socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0), "socket");
        int yes = 1;
        checked(setsockopt(_listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)), "SO_REUSEADDR");
        checked(setsockopt(_listener, SOL_SOCKET, SO_REUSEPORT, &yes, sizeof(yes)), "SO_REUSEPORT");
        checked(bind(_listener, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)), "bind");
        checked(::listen(_listener, SOMAXCONN), "listen");
        _accept = [this, message, state] {
            int fd = accept4(_listener, nullptr, nullptr, SOCK_NONBLOCK | SOCK_CLOEXEC);
            if (fd >= 0) attach(fd, message, state);
        };
        watch(EPOLL_CTL_ADD, _listener, 1, EPOLLIN);
    }

    TcpConnection::ptr EventLoop::connect(const std::string& ip, int port, TcpConnection::MessageCallback message,
                                          TcpConnection::StateCallback state)
    {
        // The public client constructor waits for establishment. Only its caller blocks.
        auto addr = address(ip, port);
        int fd;
        int delayMs = 500;
        for (;;)
        {
            fd = checked(socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0), "socket");
            if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0) break;
            int error = errno;
            close(fd);
            if (error == EINTR) continue;
            if (error != ECONNREFUSED && error != ENETUNREACH && error != EAGAIN &&
                error != EADDRNOTAVAIL && error != EADDRINUSE && error != ETIMEDOUT)
                throw std::system_error(error, std::generic_category(), "connect");
            std::this_thread::sleep_for(std::chrono::milliseconds(delayMs));
            delayMs = std::min(delayMs * 2, 30000);
        }
        if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0)
        {
            int error = errno;
            close(fd);
            throw std::system_error(error, std::generic_category(), "fcntl");
        }
        auto task = std::make_shared<std::packaged_task<TcpConnection::ptr()>>(
            [this, fd, message, state] { return attach(fd, message, state); });
        auto result = task->get_future();
        post([task] { (*task)(); });
        return result.get();
    }

    void EventLoop::disconnect(const TcpConnection::ptr& conn)
    {
        auto task = std::make_shared<std::packaged_task<void()>>([conn] { conn->closeInLoop(); });
        auto done = task->get_future();
        post([task] { (*task)(); });
        done.get(); // No callbacks can reach the client after this barrier.
    }

    TcpConnection::TcpConnection(const std::shared_ptr<EventLoop>& loop, int fd, uint64_t id,
                                 MessageCallback message, StateCallback state)
        : _loop(loop), _fd(fd), _id(id), _message(std::move(message)), _state(std::move(state))
    {}

    TcpConnection::~TcpConnection()
    {
        if (_fd >= 0) close(_fd);
    }

    void TcpConnection::handleEvent(uint32_t events)
    {
        if (events & (EPOLLIN | EPOLLHUP | EPOLLERR))
        {
            char data[16384];
            ssize_t n = recv(_fd, data, sizeof(data), 0);
            if (n > 0)
            {
                _input.append(data, n);
                _message(shared_from_this(), _input);
            }
            else if (n == 0 || (errno != EAGAIN && errno != EINTR))
                closeInLoop();
        }
        if (connected() && (events & EPOLLOUT)) flush();
    }

    void TcpConnection::send(std::string data)
    {
        auto loop = _loop.lock();
        if (!loop || !connected()) return;
        auto self = shared_from_this();
        auto bytes = std::make_shared<std::string>(std::move(data));
        loop->post([self, bytes] {
            if (!self->connected()) return;
            self->_output.push_back(std::move(*bytes));
            if (self->_output.size() == 1) self->flush();
        });
    }

    void TcpConnection::flush()
    {
        auto loop = _loop.lock();
        while (!_output.empty())
        {
            const auto& data = _output.front();
            ssize_t n = ::send(_fd, data.data() + _offset, data.size() - _offset, MSG_NOSIGNAL);
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 && errno == EAGAIN)
            {
                loop->watch(EPOLL_CTL_MOD, _fd, _id, EPOLLIN | EPOLLOUT);
                return;
            }
            if (n <= 0)
            {
                closeInLoop();
                return;
            }
            _offset += n;
            if (_offset == data.size())
            {
                _output.pop_front();
                _offset = 0;
            }
        }
        loop->watch(EPOLL_CTL_MOD, _fd, _id, EPOLLIN);
    }

    void TcpConnection::shutdown()
    {
        auto loop = _loop.lock();
        auto self = shared_from_this();
        if (loop) loop->post([self] { self->closeInLoop(); });
    }

    void TcpConnection::closeInLoop()
    {
        if (!_connected.exchange(false)) return;
        _loop.lock()->_connections.erase(_id);
        close(_fd); // Closing also removes this socket from epoll.
        _fd = -1;
        _output.clear();
        if (_state) _state(shared_from_this());
    }
}
