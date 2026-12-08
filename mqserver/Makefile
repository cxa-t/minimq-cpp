NETWORK = ../mqcommon/mq_network.cc ../mqcommon/mq_codec.cc

LFLAG= -lprotobuf -lsqlite3 -pthread -lz
mqserver:mq_server.cc ../mqcommon/mq_msg.pb.cc ../mqcommon/mq_proto.pb.cc $(NETWORK)
	g++ -g -std=c++11 $^ -o $@  $(LFLAG)

.PHONY:clean
clean:
	rm -f mqserver