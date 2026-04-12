#pragma once

#include <string>
#include <vector>
#include <map>
#include <poll.h>

#include "Client.hpp"
#include "Message.hpp"
#include "Channel.hpp"

class Server {
public:
    static const std::string NAME;     // "ircserv"
    static const std::string VERSION;  // "1.0"

    Server(int port, const std::string& password);
    ~Server();

    void run();
    static bool isRunning();

    // commands/*.cpp から参照するため public
    void     _sendToClient(int fd, const std::string& msg);
    void     _sendNumeric(Client* client, const std::string& code,
                          const std::string& msg);
    Client*  _findClientByNick(const std::string& nick) const;
    Channel* _findChannel(const std::string& name) const;
    Channel* _getOrCreateChannel(const std::string& name);
    void     _broadcastToChannel(Channel* channel, Client* sender,
                                 const std::string& msg, bool includeSender);

private:
    int                            _serverFd;
    int                            _port;
    std::string                    _password;
    std::vector<pollfd>            _pollfds;
    std::map<int, Client*>         _clients;
    std::map<std::string, Channel*> _channels;

    // ── ソケット・接続管理 ──
    void _setupSocket();
    void _acceptClient();
    void _handleClient(int fd);
    void _disconnectClient(int fd, const std::string& quitReason = "Client Quit");
    void _flushClientSend(int fd);
    void _setPollout(int fd, bool enabled);

    // ── コマンドディスパッチ ──
    void _dispatchCommand(Client* client, const std::string& line);

    // ── 認証コマンド (commands/Auth.cpp) ──
    void _cmdPass(Client* client, const Message& msg);
    void _cmdNick(Client* client, const Message& msg);
    void _cmdUser(Client* client, const Message& msg);

    // ── 雑コマンド (commands/Misc.cpp) ──
    void _cmdPing(Client* client, const Message& msg);
    void _cmdQuit(Client* client, const Message& msg);

    // ── メッセージング (commands/Messaging.cpp) ──
    void _cmdPrivmsg(Client* client, const Message& msg);
    void _cmdNotice(Client* client, const Message& msg);

    // ── チャンネル (commands/Channel.cpp) ──
    void _cmdJoin(Client* client, const Message& msg);
    void _cmdPart(Client* client, const Message& msg);
    void _cmdTopic(Client* client, const Message& msg);
    void _cmdKick(Client* client, const Message& msg);
    void _cmdInvite(Client* client, const Message& msg);
    void _cmdMode(Client* client, const Message& msg);

    // ── ユーティリティ ──
    bool _isNickInUse(const std::string& nick) const;
    bool _isValidNick(const std::string& nick) const;
    void _checkRegistration(Client* client);
    void _sendWelcome(Client* client);
    bool _isValidChannelName(const std::string& name) const;

    // コピー禁止
    Server(const Server&);
    Server& operator=(const Server&);
};
