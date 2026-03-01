#include "Server.hpp"
#include "IrcNumerics.hpp"

// ============================================================
// PASS <password>
// ============================================================

void Server::_cmdPass(Client* client, const Message& msg)
{
    // 登録済みには変更不可
    if (client->isRegistered())
    {
        _sendNumeric(client, ERR_ALREADYREGISTRED,
                     ":Unauthorized command (already registered)");
        return;
    }
    if (msg.getParam(0).empty())
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "PASS :Not enough parameters");
        return;
    }
    if (msg.getParam(0) != _password)
    {
        _sendNumeric(client, ERR_PASSWDMISMATCH, ":Password incorrect");
        return;
    }
    client->setPassOk(true);
    _checkRegistration(client);
}

// ============================================================
// NICK <nickname>
// ============================================================

void Server::_cmdNick(Client* client, const Message& msg)
{
    if (msg.getParam(0).empty())
    {
        _sendNumeric(client, ERR_NONICKNAMEGIVEN, ":No nickname given");
        return;
    }

    const std::string nick = msg.getParam(0);

    if (!_isValidNick(nick))
    {
        _sendNumeric(client, ERR_ERRONEUSNICKNAME,
                     nick + " :Erroneous nickname");
        return;
    }

    // 自分が既に同じニックを持っている → no-op
    if (client->getNick() == nick)
        return;

    // 他のクライアントが使用中かチェック
    if (_isNickInUse(nick))
    {
        _sendNumeric(client, ERR_NICKNAMEINUSE,
                     nick + " :Nickname is already in use");
        return;
    }

    if (client->isRegistered())
    {
        // 登録済み: ニック変更を自分に通知
        // Phase 4 でチャンネルメンバーへのブロードキャストを追加
        std::string oldPrefix = client->getPrefix();
        client->setNick(nick);
        _sendToClient(client->getFd(), ":" + oldPrefix + " NICK :" + nick);
    }
    else
    {
        client->setNick(nick);
        _checkRegistration(client);
    }
}

// ============================================================
// USER <username> <mode> <unused> :<realname>
// ============================================================

void Server::_cmdUser(Client* client, const Message& msg)
{
    if (client->isRegistered())
    {
        _sendNumeric(client, ERR_ALREADYREGISTRED,
                     ":Unauthorized command (already registered)");
        return;
    }
    // 最低 4 パラメータ必要: username mode unused :realname
    if (msg.getParams().size() < 4)
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "USER :Not enough parameters");
        return;
    }
    client->setUsername(msg.getParam(0));
    client->setRealname(msg.getParam(3));
    _checkRegistration(client);
}
