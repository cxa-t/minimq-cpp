#ifndef __M_ROUTE_H__
#define __M_ROUTE_H__

#include "../mqcommon/mq_logger.hpp"
#include "../mqcommon/mq_helper.hpp"
#include "../mqcommon/mq_msg.pb.h"

namespace minimq
{
    class Router
    {
    public:
        static bool isLegalRoutingKey(const std::string& route_key)
        {
            for(auto& ch : route_key)
            {
                if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '.')
                    continue;
                else 
                    return false;                
            }
            return true;
        }
        static bool isLegalBindingKey(const std::string& binding_key)
        {
            //1. 判断是否包含有非法字符， 合法字符：a~z, A~Z, 0~9, ., _, *, #
            for(auto& ch : binding_key)
            {
                if((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '.' || ch == '*' || ch == '#')
                    continue;
                else 
                    return false;                
            }
            //2. *和#必须独立存在:  news.music#.*.#
            std::vector<std::string> words;
            StrHelper::split(binding_key, ".", words);
            for(auto& word : words)
            {
                if(word.size() > 1 && (word.find("#") != std::string::npos || word.find("*") != std::string::npos))
                    return false;
            }
            //3. *和#不能连续出现
            for(int i = 1; i < words.size(); i++)
            {
                if(words[i] == "#" && words[i - 1] == "*") return false;
                if(words[i] == "#" && words[i - 1] == "#") return false;
                if(words[i] == "*" && words[i - 1] == "#") return false;
            }
            return true;
        }

        static bool route(ExchangeType type, const std::string &routing_key, const std::string &binding_key) 
        {
            if(type == ExchangeType::FANOUT) return true;
            if(type == ExchangeType::DIRECT) return (routing_key == binding_key);
            
            //主题交换：要进行模式匹配    news.#   &   news.music.pop
            //1. 将binding_key与routing_key进行字符串分割，得到各个的单词数组
            std::vector<std::string> rkeys;
            std::vector<std::string> bkeys;
            int n_rkey = StrHelper::split(routing_key, ".", rkeys);
            int n_bkey = StrHelper::split(binding_key, ".", bkeys);
            //2. 定义标记数组，并初始化[0][0]位置为true，其他位置为false
            std::vector<std::vector<bool>> dp(n_bkey + 1, std::vector<bool>(n_rkey + 1, false));
            dp[0][0] = true;
            //3. 如果binding_key以#起始，则将#对应行的第0列置为1.
            for(int i = 1; i <= n_bkey; i++)
            {
                if(bkeys[i - 1] == "#")
                {
                    dp[i][0] = true;
                    continue;
                }
                break;
            }
            //4. 使用routing_key中的每个单词与binding_key中的每个单词进行匹配并标记数组
            //routing_key是由数据、字母和下划线构成， 并且可以使用 . 划分成若干部分。
            for(int i = 1; i <= n_bkey; i++)
            {
                for(int j = 1; j <= n_rkey; j++)
                {
                    //如果当前bkey是个*，或者两个单词相同，表示单词匹配成功，则从左上方继承结果
                    if(bkeys[i - 1] == rkeys[j - 1] || bkeys[i - 1] == "*")
                        dp[i][j] = dp[i - 1][j - 1];
                    //如果当前bkey是个#，则需要从左上，左边，上边继承结果
                    else if(bkeys[i - 1] == "#")
                        dp[i][j] = dp[i - 1][j] | dp[i][j - 1] | dp[i - 1][j - 1];
                }
            }
            return dp[n_bkey][n_rkey];
        }
    };
}

#endif
