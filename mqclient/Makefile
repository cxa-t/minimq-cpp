NETWORK = ../mqcommon/mq_network.cc ../mqcommon/mq_codec.cc

all:publish_client consume_client
publish_client : publish_client.cc ../mqcommon/mq_proto.pb.cc ../mqcommon/mq_msg.pb.cc $(NETWORK)
	g++ -g -std=c++11 $^ -o $@ -pthread -lprotobuf -lz
consume_client : consume_client.cc ../mqcommon/mq_proto.pb.cc ../mqcommon/mq_msg.pb.cc $(NETWORK)
	g++ -g -std=c++11 $^ -o $@ -pthread -lprotobuf -lz

.PHONY:clean
clean:
	rm -f publish_client consume_client