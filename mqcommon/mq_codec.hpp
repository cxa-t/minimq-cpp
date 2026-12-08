#pragma once

#include "mq_network.hpp"
#include <google/protobuf/message.h>

namespace minimq
{
    using ProtobufMessagePtr = std::shared_ptr<google::protobuf::Message>;
    using ProtobufCallback = std::function<void(const TcpConnection::ptr&, const ProtobufMessagePtr&)>;

    class ProtobufDispatcher
    {
    public:
        explicit ProtobufDispatcher(ProtobufCallback fallback) : _fallback(std::move(fallback)) {}

        template<class T>
        void registerMessageCallback(std::function<void(const TcpConnection::ptr&, const std::shared_ptr<T>&)> handler)
        {
            _handlers[T::descriptor()] = [handler](const TcpConnection::ptr& conn, const ProtobufMessagePtr& msg) {
                handler(conn, std::static_pointer_cast<T>(msg));
            };
        }

        void onProtobufMessage(const TcpConnection::ptr& conn, const ProtobufMessagePtr& msg) const
        {
            auto it = _handlers.find(msg->GetDescriptor());
            (it == _handlers.end() ? _fallback : it->second)(conn, msg);
        }
    private:
        ProtobufCallback _fallback;
        std::unordered_map<const google::protobuf::Descriptor*, ProtobufCallback> _handlers;
    };

    class ProtobufCodec
    {
    public:
        explicit ProtobufCodec(ProtobufCallback callback) : _callback(std::move(callback)) {}
        void send(const TcpConnection::ptr& conn, const google::protobuf::Message& msg) const;
        void onMessage(const TcpConnection::ptr& conn, std::string& buffer) const;
    private:
        ProtobufCallback _callback;
    };
}
