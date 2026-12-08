#ifndef __M_WORKER_H__
#define __M_WORKER_H__
#include "../mqcommon/mq_network.hpp"
#include "../mqcommon/mq_logger.hpp"
#include "../mqcommon/mq_helper.hpp"
#include "../mqcommon/mq_threadpool.hpp"

namespace minimq 
{
    class AsyncWorker 
    {
    public:
        using ptr = std::shared_ptr<AsyncWorker>;
        AsyncWorker() : loop(std::make_shared<EventLoop>()), _thread([this] { loop->loop(); }) {}
        ~AsyncWorker()
        {
            loop->stop();
            _thread.join();
        }
        std::shared_ptr<EventLoop> loop;
        threadpool pool;
    private:
        std::thread _thread;
    };
}

#endif