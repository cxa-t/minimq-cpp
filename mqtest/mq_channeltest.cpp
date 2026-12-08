#include "../mqserver/mq_channel.hpp"

int main()
{
    minimq::ChannelManager::ptr cmp = std::make_shared<minimq::ChannelManager>();

    cmp->openChannel("c1", 
        std::make_shared<minimq::VirtualHost>("host1", "./data/host1/message/", "./data/host1/host1.db"),
        std::make_shared<minimq::ConsumerManager>(),
        minimq::ProtobufCodecPtr(),
        minimq::TcpConnection::ptr(),
        threadpool::ptr());
    return 0;
}