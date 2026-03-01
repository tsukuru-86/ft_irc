#include "Server.hpp"

#include <iostream>
#include <cstdlib>
#include <stdexcept>
#include <csignal>

// Ctrl+C でループを抜けるためのフラグ
static volatile sig_atomic_t g_running = 1;

static void sigHandler(int /*sig*/)
{
    g_running = 0;
    std::cout << "\nInterrupt received. Shutting down..." << std::endl;
    std::exit(0); // Server デストラクタで後片付け
}

int main(int argc, char* argv[])
{
    if (argc != 3)
    {
        std::cerr << "Usage: " << argv[0] << " <port> <password>" << std::endl;
        return 1;
    }

    // ポート番号の検証
    char* end;
    long port = std::strtol(argv[1], &end, 10);
    if (*end != '\0' || port <= 0 || port > 65535)
    {
        std::cerr << "Error: Invalid port number: " << argv[1] << std::endl;
        return 1;
    }

    // パスワードの検証
    std::string password(argv[2]);
    if (password.empty())
    {
        std::cerr << "Error: Password cannot be empty." << std::endl;
        return 1;
    }

    // シグナルハンドラ登録
    signal(SIGINT,  sigHandler);
    signal(SIGTERM, sigHandler);
    signal(SIGPIPE, SIG_IGN); // 切断済みクライアントへの send() でクラッシュしない

    try
    {
        Server server(static_cast<int>(port), password);
        server.run();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Fatal: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
