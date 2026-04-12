#include "Server.hpp"
#include "IrcNumerics.hpp"

#include <iostream>
#include <cctype>
#include <set>
#include <stdexcept>
#include <cstring>
#include <cerrno>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <netdb.h>

const std::string Server::NAME    = "ircserv";
const std::string Server::VERSION = "1.0";

static const size_t MAX_RECV_BUFFER_SIZE = 64 * 1024;
static const size_t MAX_LINE_LENGTH      = 512;
static const size_t MAX_SEND_BUFFER_SIZE = 256 * 1024;

// ============================================================
// コンストラクタ / デストラクタ
// ============================================================

Server::Server(int port, const std::string& password)
    : _serverFd(-1), _port(port), _password(password)
{
    _setupSocket();
}

Server::~Server()
{
    for (std::map<int, Client*>::iterator it = _clients.begin();
         it != _clients.end(); ++it)
    {
        close(it->first);
        delete it->second;
    }
    for (std::map<std::string, Channel*>::iterator it = _channels.begin();
         it != _channels.end(); ++it)
    {
        delete it->second;
    }
    if (_serverFd != -1)
        close(_serverFd);
    std::cout << "Server shut down." << std::endl;
}

// ============================================================
// ソケット初期化
// ============================================================

void Server::_setupSocket()
{
    // 1. ソケット生成
    _serverFd = socket(AF_INET, SOCK_STREAM, 0);
    if (_serverFd < 0)
        throw std::runtime_error(std::string("socket: ") + strerror(errno));

    // 2. SO_REUSEADDR（再起動後すぐにポートを再利用できるようにする）
    int opt = 1;
    if (setsockopt(_serverFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
        throw std::runtime_error(std::string("setsockopt: ") + strerror(errno));

    // 3. ノンブロッキング（macOS 規定の方法）
    if (fcntl(_serverFd, F_SETFL, O_NONBLOCK) < 0)
        throw std::runtime_error(std::string("fcntl: ") + strerror(errno));

    // 4. bind
    struct sockaddr_in addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family      = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port        = htons(static_cast<uint16_t>(_port));

    if (bind(_serverFd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0)
        throw std::runtime_error(std::string("bind: ") + strerror(errno));

    // 5. listen
    if (listen(_serverFd, SOMAXCONN) < 0)
        throw std::runtime_error(std::string("listen: ") + strerror(errno));

    // 6. サーバー fd を pollfd 配列に登録
    pollfd pfd;
    pfd.fd      = _serverFd;
    pfd.events  = POLLIN;
    pfd.revents = 0;
    _pollfds.push_back(pfd);

    std::cout << "Server listening on port " << _port << std::endl;
}

// ============================================================
// メインループ
// ============================================================

void Server::run()
{
    while (isRunning())
    {
        int ret = poll(&_pollfds[0], static_cast<nfds_t>(_pollfds.size()), 1000);
        if (ret < 0)
        {
            if (errno == EINTR)
                continue;
            throw std::runtime_error(std::string("poll: ") + strerror(errno));
        }
        if (ret == 0)
            continue;

        // 新規接続チェック（_pollfds[0] = サーバー fd）
        if (_pollfds[0].revents & POLLIN)
            _acceptClient();

        // 既存クライアントのイベントを収集してから処理
        // （_disconnectClient が _pollfds を変更するためコピーしておく）
        std::vector<int> toProcess;
        std::vector<int> toFlush;
        for (size_t i = 1; i < _pollfds.size(); ++i)
        {
            if (_pollfds[i].revents & (POLLIN | POLLHUP | POLLERR))
                toProcess.push_back(_pollfds[i].fd);
            if (_pollfds[i].revents & POLLOUT)
                toFlush.push_back(_pollfds[i].fd);
        }

        for (size_t i = 0; i < toProcess.size(); ++i)
        {
            if (_clients.count(toProcess[i]))
                _handleClient(toProcess[i]);
        }

        for (size_t i = 0; i < toFlush.size(); ++i)
        {
            if (_clients.count(toFlush[i]))
                _flushClientSend(toFlush[i]);
        }
    }
}

// ============================================================
// 新規クライアントの接続受付
// ============================================================

void Server::_acceptClient()
{
    struct sockaddr_in clientAddr;
    socklen_t addrLen = sizeof(clientAddr);

    int clientFd = accept(_serverFd,
                          reinterpret_cast<struct sockaddr*>(&clientAddr),
                          &addrLen);
    if (clientFd < 0)
    {
        std::cerr << "accept: " << strerror(errno) << std::endl;
        return;
    }

    // クライアント fd をノンブロッキングに設定
    if (fcntl(clientFd, F_SETFL, O_NONBLOCK) < 0)
    {
        std::cerr << "fcntl: " << strerror(errno) << std::endl;
        close(clientFd);
        return;
    }

    // ホスト名取得（失敗時は IP アドレス文字列にフォールバック）
    char hostbuf[NI_MAXHOST];
    if (getnameinfo(reinterpret_cast<struct sockaddr*>(&clientAddr), addrLen,
                    hostbuf, sizeof(hostbuf), NULL, 0, NI_NUMERICHOST) != 0)
    {
        std::strncpy(hostbuf, inet_ntoa(clientAddr.sin_addr), sizeof(hostbuf) - 1);
        hostbuf[sizeof(hostbuf) - 1] = '\0';
    }

    // Client オブジェクト生成
    Client* client = new Client(clientFd, std::string(hostbuf));
    _clients[clientFd] = client;

    // pollfd に追加
    pollfd pfd;
    pfd.fd      = clientFd;
    pfd.events  = POLLIN;
    pfd.revents = 0;
    _pollfds.push_back(pfd);

    std::cout << "[+] Client connected: fd=" << clientFd
              << " host=" << hostbuf << std::endl;
}

// ============================================================
// クライアントからのデータ受信・処理
// ============================================================

void Server::_handleClient(int fd)
{
    char buf[4096];
    ssize_t n = recv(fd, buf, sizeof(buf) - 1, 0);

    if (n <= 0)
    {
        // n == 0: 正常切断  /  n < 0 && errno != EAGAIN: エラー切断
        if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
            return;
        _disconnectClient(fd);
        return;
    }

    buf[n] = '\0';
    _clients[fd]->appendRecvBuf(std::string(buf, static_cast<size_t>(n)));

    if (_clients[fd]->getRecvBuf().size() > MAX_RECV_BUFFER_SIZE)
    {
        _sendToClient(fd, "ERROR :Input buffer overflow");
        _disconnectClient(fd);
        return;
    }

    // 完全な行が揃ったものから順に処理
    std::string line;
    while (_clients.count(fd) && _clients[fd]->extractLine(line))
    {
        if (line.size() > MAX_LINE_LENGTH)
        {
            _sendToClient(fd, ":" + NAME + " " + ERR_UNKNOWNCOMMAND +
                              " * :Input line too long");
            continue;
        }
        std::cout << "[fd=" << fd << "] << " << line << std::endl;
        _dispatchCommand(_clients[fd], line);
    }
}

// ============================================================
// クライアントの切断処理
// ============================================================

void Server::_disconnectClient(int fd, const std::string& quitReason)
{
    std::cout << "[-] Client disconnected: fd=" << fd << std::endl;

    Client* leaving = NULL;
    if (_clients.count(fd))
        leaving = _clients[fd];

    // 参加中チャンネルメンバーに QUIT を通知し、チャンネルから外す
    if (leaving)
    {
        std::string quitMsg = ":" + leaving->getPrefix() + " QUIT :" + quitReason;

        // 通知済みクライアントを記録（重複送信防止）
        std::set<int> notified;
        notified.insert(fd);

        for (std::map<std::string, Channel*>::iterator it = _channels.begin();
             it != _channels.end();)
        {
            Channel* channel = it->second;
            if (channel->isMember(leaving))
            {
                // QUIT メッセージをチャンネルメンバーに送信
                const std::set<Client*>& members = channel->getMembers();
                for (std::set<Client*>::const_iterator m = members.begin();
                     m != members.end(); ++m)
                {
                    if (notified.find((*m)->getFd()) == notified.end())
                    {
                        _sendToClient((*m)->getFd(), quitMsg);
                        notified.insert((*m)->getFd());
                    }
                }

                channel->removeMember(leaving);

                if (channel->memberCount() > 0)
                {
                    // オペレーター不在なら先頭メンバーを昇格
                    bool hasOperator = false;
                    const std::set<Client*>& remainingMembers = channel->getMembers();
                    for (std::set<Client*>::const_iterator m = remainingMembers.begin();
                         m != remainingMembers.end(); ++m)
                    {
                        if (channel->isOperator(*m))
                        {
                            hasOperator = true;
                            break;
                        }
                    }
                    if (!hasOperator)
                        channel->addOperator(*remainingMembers.begin());

                    ++it;
                }
                else
                {
                    delete channel;
                    _channels.erase(it++);
                }
            }
            else
            {
                ++it;
            }
        }
    }

    for (std::vector<pollfd>::iterator it = _pollfds.begin();
         it != _pollfds.end(); ++it)
    {
        if (it->fd == fd)
        {
            _pollfds.erase(it);
            break;
        }
    }

    delete _clients[fd];
    _clients.erase(fd);
    close(fd);
}

// ============================================================
// メッセージ送信ヘルパー
// ============================================================

void Server::_sendToClient(int fd, const std::string& msg)
{
    if (!_clients.count(fd))
        return;

    Client* client = _clients[fd];
    client->appendSendBuf(msg + "\r\n");

    if (client->getSendBuf().size() > MAX_SEND_BUFFER_SIZE)
    {
        _disconnectClient(fd);
        return;
    }

    _flushClientSend(fd);
}

void Server::_setPollout(int fd, bool enabled)
{
    for (size_t i = 1; i < _pollfds.size(); ++i)
    {
        if (_pollfds[i].fd == fd)
        {
            if (enabled)
                _pollfds[i].events = POLLIN | POLLOUT;
            else
                _pollfds[i].events = POLLIN;
            return;
        }
    }
}

void Server::_flushClientSend(int fd)
{
    if (!_clients.count(fd))
        return;

    Client* client = _clients[fd];
    if (!client->hasPendingSend())
    {
        _setPollout(fd, false);
        return;
    }

    const std::string& out = client->getSendBuf();
    ssize_t sent = send(fd, out.c_str(), out.size(), 0);

    if (sent > 0)
        client->consumeSendBuf(static_cast<size_t>(sent));
    else if (sent < 0 && errno != EAGAIN && errno != EWOULDBLOCK)
    {
        _disconnectClient(fd);
        return;
    }

    _setPollout(fd, client->hasPendingSend());
}

// ":ircserv NNN nick :text" 形式
void Server::_sendNumeric(Client* client, const std::string& code,
                          const std::string& msg)
{
    std::string nick = client->getNick().empty() ? "*" : client->getNick();
    _sendToClient(client->getFd(),
                  ":" + NAME + " " + code + " " + nick + " " + msg);
}

// ============================================================
// コマンドディスパッチ
// ============================================================

void Server::_dispatchCommand(Client* client, const std::string& line)
{
    if (line.empty()) return;

    Message msg(line);
    const std::string& cmd = msg.getCommand();

    // 未登録でも使えるコマンド
    if      (cmd == "PASS") _cmdPass(client, msg);
    else if (cmd == "NICK") _cmdNick(client, msg);
    else if (cmd == "USER") _cmdUser(client, msg);
    else if (cmd == "PING") _cmdPing(client, msg);
    else if (cmd == "PONG") { /* ignore */ }
    else if (cmd == "QUIT") _cmdQuit(client, msg);
    // 登録必須コマンド
    else if (!client->isRegistered())
        _sendNumeric(client, ERR_NOTREGISTERED, ":You have not registered");
    else if (cmd == "PRIVMSG") _cmdPrivmsg(client, msg);
    else if (cmd == "NOTICE")  _cmdNotice(client, msg);
    else if (cmd == "JOIN")    _cmdJoin(client, msg);
    else if (cmd == "PART")    _cmdPart(client, msg);
    else if (cmd == "TOPIC")   _cmdTopic(client, msg);
    else if (cmd == "KICK")    _cmdKick(client, msg);
    else if (cmd == "INVITE")  _cmdInvite(client, msg);
    else if (cmd == "MODE")    _cmdMode(client, msg);
    else
        _sendNumeric(client, ERR_UNKNOWNCOMMAND, cmd + " :Unknown command");
}

// ============================================================
// ユーティリティ
// ============================================================

/*
 * RFC 1459 ニックネーム検証
 * 先頭: 英字 or special ([]\\`^{}|_)
 * 以降: 英数字 or special or '-'
 * 最大 30 文字
 */
bool Server::_isValidNick(const std::string& nick) const
{
    if (nick.empty() || nick.size() > 30)
        return false;

    const std::string special = "[]\\`^{}|_";
    char c = nick[0];
    if (!std::isalpha(static_cast<unsigned char>(c)) &&
        special.find(c) == std::string::npos)
        return false;

    for (size_t i = 1; i < nick.size(); ++i)
    {
        c = nick[i];
        if (!std::isalnum(static_cast<unsigned char>(c)) &&
            special.find(c) == std::string::npos && c != '-')
            return false;
    }
    return true;
}

bool Server::_isNickInUse(const std::string& nick) const
{
    for (std::map<int, Client*>::const_iterator it = _clients.begin();
         it != _clients.end(); ++it)
    {
        if (it->second->getNick() == nick)
            return true;
    }
    return false;
}

Client* Server::_findClientByNick(const std::string& nick) const
{
    for (std::map<int, Client*>::const_iterator it = _clients.begin();
         it != _clients.end(); ++it)
    {
        if (it->second->getNick() == nick)
            return it->second;
    }
    return NULL;
}

/*
 * PASS + NICK + USER が揃ったときに Welcome を送る
 */
void Server::_checkRegistration(Client* client)
{
    if (!client->isRegistered()     &&
        client->isPassOk()          &&
        !client->getNick().empty()  &&
        !client->getUsername().empty())
    {
        _sendWelcome(client);
    }
}

void Server::_sendWelcome(Client* client)
{
    client->setRegistered(true);
    _sendNumeric(client, RPL_WELCOME,
                 ":Welcome to the IRC Network, " + client->getPrefix());
    _sendNumeric(client, RPL_YOURHOST,
                 ":Your host is " + NAME + ", running version " + VERSION);
    _sendNumeric(client, RPL_CREATED,
                 ":This server was created long ago");
    _sendNumeric(client, RPL_MYINFO,
                 NAME + " " + VERSION + " o itkol");
    std::cout << "[registered] " << client->getNick()
              << " (" << client->getPrefix() << ")" << std::endl;
}

// ============================================================
// チャンネル関連ユーティリティ
// ============================================================

bool Server::_isValidChannelName(const std::string& name) const
{
    if (name.empty() || name.size() > 50)
        return false;
    if (name[0] != '#' && name[0] != '&')
        return false;
    // スペース、カンマ、制御文字禁止
    for (size_t i = 1; i < name.size(); ++i)
    {
        char c = name[i];
        if (c == ' ' || c == ',' || c == '\x07' || c == '\0')
            return false;
    }
    return true;
}

Channel* Server::_findChannel(const std::string& name) const
{
    std::map<std::string, Channel*>::const_iterator it = _channels.find(name);
    if (it != _channels.end())
        return it->second;
    return NULL;
}

Channel* Server::_getOrCreateChannel(const std::string& name)
{
    Channel* ch = _findChannel(name);
    if (!ch)
    {
        ch = new Channel(name);
        _channels[name] = ch;
        std::cout << "[channel] created: " << name << std::endl;
    }
    return ch;
}

void Server::_broadcastToChannel(Channel* channel, Client* sender,
                                 const std::string& msg, bool includeSender)
{
    const std::set<Client*>& members = channel->getMembers();
    for (std::set<Client*>::const_iterator it = members.begin();
         it != members.end(); ++it)
    {
        if (!includeSender && *it == sender)
            continue;
        _sendToClient((*it)->getFd(), msg);
    }
}
