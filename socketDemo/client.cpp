#include <iostream>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <string>
#include <cstring>

const int PORT = 8080;
const int BUFFER_SIZE = 1024;

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};

    // 创建socket
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        std::cout << "Socket创建错误" << std::endl;
        return -1;
    }

    // 配置服务器地址
    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    // 转换IP地址
    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        std::cout << "无效的地址/不支持的地址" << std::endl;
        return -1;
    }

    // 连接到服务器
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        std::cout << "连接失败" << std::endl;
        return -1;
    }

    std::cout << "成功连接到服务器!" << std::endl;
    std::cout << "输入消息发送给服务器 (输入 'quit' 退出):" << std::endl;

    std::string message;
    while (true) {
        std::cout << "> ";
        std::getline(std::cin, message);

        // 发送消息到服务器
        send(sock, message.c_str(), message.length(), 0);

        if (message == "quit") {
            std::cout << "退出客户端..." << std::endl;
            break;
        }

        // 接收服务器响应
        memset(buffer, 0, BUFFER_SIZE);
        int valread = read(sock, buffer, BUFFER_SIZE);

        if (valread > 0) {
            std::cout << "服务器响应: " << buffer << std::endl;
        } else {
            std::cout << "服务器断开连接" << std::endl;
            break;
        }
    }

    close(sock);
    return 0;
}
