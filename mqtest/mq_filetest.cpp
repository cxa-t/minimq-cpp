#include "../mqcommon/mq_helper.hpp"

int main()
{
    minimq::FileHelper helper("../mqcommon/logger.hpp");
    DLOG("是否存在：%d", helper.exists());
    DLOG("文件大小：%ld", helper.size());

    // minimq::FileHelper tmp_helper("./aaa/bbb/ccc/tmp.hpp");
    // if (tmp_helper.exists() == false) {
    //     std::string path = minimq::FileHelper::parentDirectory("./aaa/bbb/ccc/tmp.hpp");
    //     // std::cout << path << std::endl;
    //     if (minimq::FileHelper(path).exists() == false) {
    //         // std::cout << "false" << std::endl;
    //         minimq::FileHelper::createDirectory(path);
    //     }
    //     minimq::FileHelper::createFile("./aaa/bbb/ccc/tmp.hpp");
    // }

    // std::string body;
    // helper.read(body);
    // DLOG("%s",body.c_str());
    // tmp_helper.write(body);
    // minimq::FileHelper tmp_helper("./aaa/bbb/ccc/tmp.hpp");
    // char str[16] = {0};
    // tmp_helper.read(str, 8, 11);
    // DLOG("[%s]", str);
    // tmp_helper.write("12345678901", 8, 11);
    // tmp_helper.rename("./aaa/bbb/ccc/test.hpp");

    // minimq::FileHelper::removeFile("./aaa/bbb/ccc/test.hpp");
    // minimq::FileHelper::removeDirectory("./aaa");
    return 0;
}