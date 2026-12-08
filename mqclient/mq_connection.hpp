#ifndef __M_CONNECTION_H__
#define __M_CONNECTION_H__

#include "../mqcommon/mq_codec.hpp"

#include "mq_channel.hpp"
#include "mq_worker.hpp"

using std::placeholders::_1;
using std::placeholders::_2;

namespace minimq 
{
    class Connection 
    {
    public:
        using ptr = std::shared_ptr<Connection>;
        Connection(const std::string &sip, int sport, const AsyncWorker::ptr &worker)
            : _dispatcher(std::bind(&Connection::onUnknownMessage, this, _1, _2))
            , _codec(std::make_shared<ProtobufCodec>( std::bind(&ProtobufDispatcher::onProtobufMessage, &_dispatcher, _1, _2)))
            , _worker(worker)
            , _channel_manager(std::make_shared<ChannelManager>())
        {
            _dispatcher.registerMessageCallback<basicCommonResponse>(std::bind(&Connection::basicResponse, this, _1, _2));
            _dispatcher.registerMessageCallback<basicConsumeResponse>(std::bind(&Connection::consumeResponse, this, _1, _2));
            _conn = _worker->loop->connect(sip, sport,
                std::bind(&ProtobufCodec::onMessage, _codec.get(), _1, _2),
                [this](const TcpConnection::ptr& conn) {
                    if (!conn->connected()) _channel_manager->disconnected();
                });
        }

        Connection(const Connection&) = delete;
        Connection& operator=(const Connection&) = delete;
        ~Connection() { _worker->loop->disconnect(_conn); }

        Channel::ptr openChannel() 
        {
            Channel::ptr channel = _channel_manager->create(_conn, _codec);
            bool ret = channel->openChannel();
            if (ret == false) 
            {
                DLOG("打开信道失败！");
                return Channel::ptr();
            }
            return channel;
        }

        void closeChannel(const Channel::ptr &channel)
        {
            channel->closeChannel();
            _channel_manager->remove(channel->cid());
        }
    private:
        void basicResponse(const TcpConnection::ptr& conn, const basicCommonResponsePtr& message)
        {
            //1. 找到信道
            Channel::ptr channel = _channel_manager->get(message->cid());
            if (channel.get() == nullptr) 
            {
                DLOG("未找到信道信息！");
                return;
            }
            //2. 将得到的响应对象，添加到信道的基础响应hash_map中
            channel->putBasicResponse(message);
        }

        void consumeResponse(const TcpConnection::ptr& conn, const basicConsumeResponsePtr& message)
        {
            //1. 找到信道
            Channel::ptr channel = _channel_manager->get(message->cid());
            if (channel.get() == nullptr) 
            {
                DLOG("未找到信道信息！");
                return;
            }
            //2. 封装异步任务（消息处理任务），抛入线程池
            _worker->pool.push([channel, message](){
                channel->consume(message);
            });
        }

        void onUnknownMessage(const TcpConnection::ptr& conn, const MessagePtr& message)
        {
            ELOG("未知消息类型 %s", message->GetTypeName().c_str());
            conn->shutdown();
        }

    private:
        TcpConnection::ptr _conn;//客户端对应的连接
        ProtobufDispatcher _dispatcher;//请求分发器
        ProtobufCodecPtr _codec;//协议处理器
        AsyncWorker::ptr _worker;
        ChannelManager::ptr _channel_manager;
    };
}

#endif
