# MiniMQ

**MiniMQ 是一个用 C++11 实现的单机消息队列中间件。** 生产者向交换机发布消息，服务端根据绑定规则把消息写入队列，再推送给订阅该队列的消费者。你可以用仓库里的三个程序，在本机观察一次发布如何经过 TCP 收发、主题路由、持久化和消费确认。

项目借鉴了 RabbitMQ 的交换机、队列和信道模型，客户端与服务端使用 MiniMQ 自己的 Protobuf 协议。当前版本的 TCP 网络层位于 `minimq` 命名空间，直接使用 Linux 的 `epoll` 和 `eventfd`。构建主程序只需编译仓库内的网络代码。

[快速开始](#快速开始) · [消息如何路由](#消息如何路由) · [客户端接口](#客户端接口) · [网络与协议](#网络与协议) · [数据与确认](#数据与确认) · [测试](#测试) · [源码导航](#源码导航)

## 快速开始

### 1. 准备构建环境

在包含 `mqcommon/mq_network.cc` 的项目根目录执行下列命令。服务端和客户端使用各自目录下的 Makefile。示例命令适用于 Linux，项目原始开发环境为 Ubuntu 22.04。

| 依赖                        | 用途                                     |
| --------------------------- | ---------------------------------------- |
| G++、GNU Make               | 按 C++11 编译服务端和两个客户端          |
| Protobuf C++ 3.20.2         | 编译仓库中已生成的 `.pb.cc`，序列化消息  |
| SQLite3 开发包、zlib 开发包 | 存储元数据、计算协议帧的 Adler-32 校验和 |
| Google Test、Python 3       | 分别用于 C++ 测试和 TCP 帧回归测试       |

在 Ubuntu 上安装基础工具和开发包：

```bash
sudo apt-get update
sudo apt-get install build-essential libsqlite3-dev zlib1g-dev
# 需要运行测试时安装
sudo apt-get install libgtest-dev python3
```

如果已经装好 Protobuf C++ 3.20.2，直接进入下一步。也可以从仓库附带的源码包构建同版本静态库。以下命令使用项目的 `build/` 目录，无需向系统目录安装 Protobuf：

```bash
mkdir -p build
tar -xzf mqthird/protobuf-all-3.20.2.tar.gz -C build
PB_DIR="$PWD/build/protobuf-3.20.2"
(
  cd "$PB_DIR" &&
  ./configure --disable-shared &&
  make -C src -j2 libprotobuf.la
)
export CPLUS_INCLUDE_PATH="$PB_DIR/src${CPLUS_INCLUDE_PATH:+:$CPLUS_INCLUDE_PATH}"
export LIBRARY_PATH="$PB_DIR/src/.libs${LIBRARY_PATH:+:$LIBRARY_PATH}"
```

在设置上述环境变量的终端中编译。仓库已包含生成的 C++ 代码，首次构建可以直接使用。

### 2. 编译三个程序

```bash
make -C mqserver
make -C mqclient
```

编译后得到服务端 `mqserver/mqserver`、生产者 `mqclient/publish_client` 和消费者 `mqclient/consume_client`。

### 3. 运行一次发布与消费

打开三个终端，分别进入项目根目录，按下列顺序运行。先启动订阅者，让它在生产者发布前完成队列绑定和订阅。

**终端一 · 启动服务端**

```bash
./mqserver/mqserver
```

默认监听 `0.0.0.0:8085`。服务端相对于**进程启动目录**创建 `./data/`，在同一目录重启才能读到同一份数据。

**终端二 · 订阅 queue2**

```bash
./mqclient/consume_client queue2
```

**终端三 · 发布示例消息**

```bash
./mqclient/publish_client
```

默认示例发布 12 条消息，订阅 `queue2` 的终端应打印其中 **11 条**。以下节选给出首尾输出：

```text
consumer1消费了消息：Hello World-0
…
consumer1消费了消息：Hello World-9
consumer1消费了消息：Hello CXA
```

生产者发完后退出。消费者保持订阅，观察结束后可在消费者和服务端终端分别按 `Ctrl+C`。两个客户端默认连接 `127.0.0.1:8085`。监听端口、数据目录和客户端连接地址分别在三个程序入口中设置。[服务端入口](mqserver/mq_server.cc) · [消费者示例](mqclient/consume_client.cc) · [生产者示例](mqclient/publish_client.cc)

## 消息如何路由

生产者指定**交换机**和消息的 **routing key**。服务端查看该交换机绑定的队列，并用每条绑定的 **binding key** 判断是否投递。队列可以有多个消费者，服务端从同一队列的订阅者中轮转选择一个接收本次投递。[路由实现](mqserver/mq_route.hpp) · [消费者选择](mqserver/mq_consumer.hpp)

| 交换机   | 匹配方式                                       | 例子                                                         |
| -------- | ---------------------------------------------- | ------------------------------------------------------------ |
| `DIRECT` | 两个键完全相等时匹配                           | 绑定 `orders.created` 匹配同名路由键                         |
| `FANOUT` | 投递给交换机绑定的每个队列                     | 两个队列绑定后，各收到一份消息                               |
| `TOPIC`  | 按点分段匹配。`*` 匹配一段，`#` 匹配零段或多段 | `news.*.pop` 匹配 `news.music.pop`；`news.music.#` 也匹配 `news.music` |

默认示例声明主题交换机 `exchange1`，给 `queue1` 绑定字面键 `queue1`，给 `queue2` 绑定 `news.music.#`。因此示例里有三种投递结果：

| 消息内容                           | routing key        | 条数 | 命中队列 |
| ---------------------------------- | ------------------ | ---: | -------- |
| `Hello World-0` 至 `Hello World-9` | `news.music.pop`   |   10 | `queue2` |
| `Hello CXA`                        | `news.music.sport` |    1 | `queue2` |
| `Hello chileme?`                   | `news.sport`       |    1 | 无       |

## 客户端接口

一个 `Connection` 对应一条 TCP 连接。通过 `openChannel()` 可以在该连接上创建逻辑信道。协议中的 `cid` 标识信道，`rid` 标识本次请求，客户端用这两个字段把响应送回发起请求的位置。[连接实现](mqclient/mq_connection.hpp) · [信道接口](mqclient/mq_channel.hpp)

| 操作                   | 接口                                                         |
| ---------------------- | ------------------------------------------------------------ |
| 打开、关闭信道         | `Connection::openChannel`、`Connection::closeChannel`        |
| 声明、删除交换机或队列 | `declareExchange`、`deleteExchange`、`declareQueue`、`deleteQueue` |
| 建立、解除绑定         | `queueBind`、`queueUnBind`                                   |
| 发布消息               | `basicPublish`                                               |
| 订阅、确认、取消订阅   | `basicConsume`、`basicAck`、`basicCancel`                    |

下面的片段可以放在发布端打开信道、完成示例绑定之后。此时 `channel` 是已经打开的 `minimq::Channel::ptr`，`exchange1` 和 `queue2` 都已声明：

```cpp
minimq::BasicProperties props;
props.set_id(minimq::UUIDHelper::uuid());
props.set_delivery_mode(minimq::DeliveryMode::DURABLE);
props.set_routing_key("news.music.live");

channel->basicPublish("exchange1", &props, "今晚八点直播");
```

这里的 `news.music.live` 命中 `queue2`。发布调用等待服务端对本次请求的响应。消费者处理完成后发出的 `basicAck` 属于另一次请求，因此发布函数返回时，消费者可能仍在处理消息。

## 网络与协议

### 一条消息经过哪些模块

```mermaid
sequenceDiagram
    participant P as 发布端 Channel
    participant B as 服务端 Broker
    participant Q as 队列
    participant C as 消费端 Channel
    P->>B: basicPublishRequest
    B->>Q: 匹配交换机绑定并入队
    B-->>P: basicCommonResponse
    Q-->>C: 服务端消费任务推送 basicConsumeResponse
    C->>B: 回调处理后发送 basicAckRequest
    B->>Q: 按消息 ID 确认
    B-->>C: basicCommonResponse
```

图中展示一次手动确认投递。服务端将推送任务交给线程池，发布响应与消费者收到推送的先后取决于线程调度。

### 从 muduo 迁移到 MiniMQ 的接口

| 原来由 muduo 提供                                            | 当前实现                                              | 具体职责                                                     |
| ------------------------------------------------------------ | ----------------------------------------------------- | ------------------------------------------------------------ |
| `TcpServer`、`TcpClient`、`InetAddress`                      | `minimq::EventLoop::listen`、`connect`                | 监听 IPv4 端口、接受连接、主动连接服务端                     |
| `EventLoop`、`EventLoopThread`、连接建立时的 `CountDownLatch` | `minimq::EventLoop`、客户端 `AsyncWorker`             | 用 `epoll` 等待就绪事件，用 `eventfd` 唤醒循环处理跨线程任务，连接注册完成后返回给调用者 |
| `TcpConnection` 和收发缓冲                                   | `minimq::TcpConnection`                               | 接收字节、排队发送，短写时保存偏移，套接字可写后继续         |
| muduo 示例的 Protobuf codec 和 dispatcher                    | `minimq::ProtobufCodec`、`minimq::ProtobufDispatcher` | 保留原有帧格式，按 Protobuf 消息描述符分发请求和响应         |

四个核心文件分别给出了[网络接口](mqcommon/mq_network.hpp)、[网络实现](mqcommon/mq_network.cc)、[编解码与分发接口](mqcommon/mq_codec.hpp)和[帧处理实现](mqcommon/mq_codec.cc)。消费端把业务回调交给工作线程，I/O 线程可继续接收响应，因此示例回调能够发送 ACK 并等待服务端应答。

### TCP 帧格式

| 顺序 | 字段             | 含义                                                         |
| ---: | ---------------- | ------------------------------------------------------------ |
|    1 | 4 字节帧长       | 后续全部字段的字节数，最大 64 MiB                            |
|    2 | 4 字节类型名长度 | 包含类型名末尾的零字节                                       |
|    3 | 类型名           | 完整 Protobuf 类型名，例如 `minimq.basicPublishRequest`，以零字节结尾 |
|    4 | 消息体           | 对应类型的 Protobuf 序列化数据                               |
|    5 | 4 字节校验和     | 对“类型名长度、类型名、消息体”计算 Adler-32                  |

定长整数采用网络字节序。一次读取只收到部分帧时，接收端保留字节等待下一次读取；一次收到多帧时，则依次解析并分发。无效帧长或校验失败会关闭该连接。[协议定义](mqcommon/mq_proto.proto) · [消息属性定义](mqcommon/mq_msg.proto)

## 数据与确认

| 数据                     | 默认位置              | 写入与恢复                                                   |
| ------------------------ | --------------------- | ------------------------------------------------------------ |
| 交换机、队列、绑定元数据 | `./data/meta.db`      | 持久化交换机和队列写入 SQLite。绑定双方均为持久化对象时，绑定关系也写入数据库 |
| 队列的持久化消息         | `./data/<队列名>.mqd` | 持久化队列中标记为 `DURABLE` 的消息随队列写入文件。服务端启动时为恢复出的队列加载有效记录 |
| 待确认消息               | 运行中的队列内存结构  | 消息从就绪队列取出后进入待确认表。收到 ACK 后移出该表，持久化记录标为无效，之后由文件整理回收空间 |

示例调用 `basicConsume("consumer1", argv[1], false, ...)`，其中 `false` 表示手动确认。回调打印消息后，用 `basicAck(bp->id())` 确认这一条。自动确认模式下，服务端在执行推送回调后确认消息。当前实现由发布触发消费任务，订阅操作本身只登记消费者。复现示例时，应先完成订阅再发布，尤其是在观察积压消息或重启恢复时。[服务端信道](mqserver/mq_channel.hpp) · [消息文件和待确认表](mqserver/mq_message.hpp)

## 测试

**协议帧回归**需要本机 Broker 正在监听 8085。在项目根目录执行：

```bash
python3 mqtest/mq_frametest.py -v
```

这三个用例直接通过 TCP 构造字节流，分别验证半包和连续多帧、慢读端接收 4 MiB 响应，以及校验和错误后服务端关闭连接。[帧测试](mqtest/mq_frametest.py)

**C++ 测试**按目标单独构建。以下命令覆盖路由、服务端连接和信道。测试程序放在临时工作目录运行，测试生成的数据与示例的 `./data/` 分开：

```bash
make -C mqtest mq_routetest mq_connectiontest mq_channeltest
repo="$PWD"
testdir="$(mktemp -d)"
(
  cd "$testdir" &&
  "$repo/mqtest/mq_routetest" &&
  "$repo/mqtest/mq_connectiontest" &&
  "$repo/mqtest/mq_channeltest"
)
```

路由测试请查看 Google Test 打印的断言结果。其他测试目标覆盖消息、虚拟主机、绑定、队列和消费者管理。[测试目标列表](mqtest/Makefile)

## 源码导航

| 想了解的问题                     | 从哪里读起                                                   |
| -------------------------------- | ------------------------------------------------------------ |
| 客户端怎样发布和订阅？           | [发布示例](mqclient/publish_client.cc)、[消费示例](mqclient/consume_client.cc)、[客户端信道](mqclient/mq_channel.hpp) |
| 谁注册和处理服务端请求？         | [Broker](mqserver/mq_broker.hpp) 注册回调，[服务端信道](mqserver/mq_channel.hpp) 执行业务操作 |
| 路由键怎样决定投递到哪个队列？   | [交换机路由](mqserver/mq_route.hpp)、[绑定管理](mqserver/mq_binding.hpp) |
| 交换机、队列和消息如何组织？     | [虚拟主机](mqserver/mq_host.hpp)、[交换机](mqserver/mq_exchange.hpp)、[队列](mqserver/mq_queue.hpp)、[消息存储](mqserver/mq_message.hpp) |
| 通信层怎样处理半包、粘包和短写？ | [TCP 事件循环](mqcommon/mq_network.cc)、[Protobuf 帧处理](mqcommon/mq_codec.cc) |
| 原来的 muduo 示例在哪里？        | [历史练习](mqdemo/muduo) 和 [第三方源码](mqthird) 中保留了迁移前的参考材料 |