#include "../mqserver/mq_connection.hpp"

int main()
{
    minimq::ConnectionManager::ptr cmp = std::make_shared<minimq::ConnectionManager>();
    cmp->newConnection(std::make_shared<minimq::VirtualHost>("host1", "./data/host1/message/", "./data/host1/host1.db"),
        std::make_shared<minimq::ConsumerManager>(),
        minimq::ProtobufCodecPtr(),
        muduo::net::TcpConnectionPtr(),
        threadpool::ptr());
    return 0;
}