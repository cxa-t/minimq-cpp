#include "../mqserver/mq_exchange.hpp"
#include <gtest/gtest.h>

minimq::ExchangeManager::ptr emp;


class ExchangeTest : public testing::Environment {
    public:
        virtual void SetUp() override {
            emp = std::make_shared<minimq::ExchangeManager>("./data/meta.db");
        }
        virtual void TearDown() override {
            //emp->clear();
            std::cout << "最后的清理！！\n";
        }
};

TEST(exchange_test, insert_test) 
{
    std::unordered_map<std::string, std::string> map = {{"k1", "v1"}};
    emp->declareExchange("exchange1", minimq::ExchangeType::DIRECT, true, false, map);
    emp->declareExchange("exchange2", minimq::ExchangeType::DIRECT, true, false, map);
    emp->declareExchange("exchange3", minimq::ExchangeType::DIRECT, true, false, map);
    emp->declareExchange("exchange4", minimq::ExchangeType::DIRECT, true, false, map);
    ASSERT_EQ(emp->size(), 4);
}

TEST(exchange_test, select_test) 
{
    ASSERT_EQ(emp->exists("exchange1"), true);
    ASSERT_EQ(emp->exists("exchange2"), false);
    ASSERT_EQ(emp->exists("exchange3"), true);
    ASSERT_EQ(emp->exists("exchange4"), true);
    minimq::Exchange::ptr exp = emp->selectExchange("exchange3");
    ASSERT_NE(exp.get(), nullptr);
    ASSERT_EQ(exp->name, "exchange3");
    ASSERT_EQ(exp->durable, true);
    ASSERT_EQ(exp->auto_delete, false);
    ASSERT_EQ(exp->type, minimq::ExchangeType::DIRECT);
    ASSERT_EQ(exp->getArgs(), std::string("k1=v1&"));
}

TEST(exchange_test, remove_test) 
{
    emp->deleteExchange("exchange3");
    minimq::Exchange::ptr exp = emp->selectExchange("exchange3");
    ASSERT_EQ(exp.get(), nullptr);
    ASSERT_EQ(emp->exists("exchange3"), false);
}

int main(int argc, char* argv[])
{
    testing::InitGoogleTest(&argc, argv);
    testing::AddGlobalTestEnvironment(new ExchangeTest);
    RUN_ALL_TESTS();
    return 0;
}