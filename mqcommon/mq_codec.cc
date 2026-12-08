#include "mq_codec.hpp"
#include <arpa/inet.h>
#include <cstring>
#include <stdexcept>
#include <zlib.h>

namespace minimq
{
    namespace
    {
        const size_t maxFrame = 64 * 1024 * 1024;

        uint32_t readWord(const char* data)
        {
            uint32_t word;
            std::memcpy(&word, data, sizeof(word));
            return ntohl(word);
        }

        void appendWord(std::string& data, uint32_t value)
        {
            value = htonl(value);
            data.append(reinterpret_cast<const char*>(&value), sizeof(value));
        }

        uint32_t checksum(const char* data, size_t length)
        {
            return adler32(1, reinterpret_cast<const Bytef*>(data), length);
        }

        ProtobufMessagePtr decode(const char* frame, size_t size)
        {
            uint32_t nameSize = readWord(frame);
            if (nameSize < 2 || nameSize > size - 8 || frame[4 + nameSize - 1] != '\0' ||
                readWord(frame + size - 4) != checksum(frame, size - 4))
                return {};
            const std::string name(frame + 4, nameSize - 1);
            auto desc = google::protobuf::DescriptorPool::generated_pool()->FindMessageTypeByName(name);
            if (!desc) return {};
            auto prototype = google::protobuf::MessageFactory::generated_factory()->GetPrototype(desc);
            if (!prototype) return {};
            ProtobufMessagePtr msg(prototype->New());
            if (!msg->ParseFromArray(frame + 4 + nameSize, size - nameSize - 8)) return {};
            return msg;
        }
    }

    void ProtobufCodec::send(const TcpConnection::ptr& conn, const google::protobuf::Message& msg) const
    {
        const std::string name = msg.GetTypeName();
        size_t size = 8 + name.size() + 1 + msg.ByteSizeLong();
        if (size > maxFrame) throw std::length_error("protobuf frame too large");
        std::string frame;
        frame.reserve(4 + size);
        appendWord(frame, size);
        appendWord(frame, name.size() + 1);
        frame.append(name.c_str(), name.size() + 1);
        if (!msg.AppendToString(&frame)) throw std::runtime_error("protobuf serialization failed");
        appendWord(frame, checksum(frame.data() + 4, frame.size() - 4));
        conn->send(std::move(frame));
    }

    void ProtobufCodec::onMessage(const TcpConnection::ptr& conn, std::string& buffer) const
    {
        size_t offset = 0;
        while (conn->connected() && buffer.size() - offset >= 4)
        {
            const char* header = buffer.data() + offset;
            size_t size = readWord(header);
            if (size < 10 || size > maxFrame)
            {
                conn->shutdown();
                return;
            }
            if (buffer.size() - offset - 4 < size) break;
            auto msg = decode(header + 4, size);
            if (!msg)
            {
                conn->shutdown();
                return;
            }
            offset += 4 + size;
            _callback(conn, msg);
        }
        buffer.erase(0, offset);
    }
}
