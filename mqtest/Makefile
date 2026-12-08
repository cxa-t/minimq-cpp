NETWORK = ../mqcommon/mq_network.cc ../mqcommon/mq_codec.cc

mq_connectiontest:mq_connectiontest.cpp ../mqcommon/mq_msg.pb.cc ../mqcommon/mq_proto.pb.cc $(NETWORK)
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3 -pthread -lz

mq_channeltest:mq_channeltest.cpp ../mqcommon/mq_msg.pb.cc ../mqcommon/mq_proto.pb.cc $(NETWORK)
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3 -pthread -lz

mq_consumertest:mq_consumertest.cpp ../mqcommon/mq_msg.pb.cc
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3

mq_routetest:mq_routetest.cpp
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3

mq_hosttest:mq_hosttest.cpp ../mqcommon/mq_msg.pb.cc
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3

mq_msgtest:mq_msgtest.cpp ../mqcommon/mq_msg.pb.cc
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3

mq_bindingtest:mq_bindingtest.cpp
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3
mq_queuetest:mq_queuetest.cpp
	g++ -g -std=c++11 $^ -o $@ -lgtest -lprotobuf -lsqlite3

my_exchangetest:my_exchangetest.cpp
	g++ -std=c++11 $^ -o $@ -lgtest -lsqlite3

mq_filetest:mq_filetest.cpp
	g++ -std=c++11 $^ -o $@

.PHONY:clean
clean:
	rm -rf mq_filetest my_exchangetest mq_queuetest mq_bindingtest mq_msgtest mq_hosttest mq_routetest mq_consumertest mq_channeltest mq_connectiontest