#include "Server.hpp"
#include "IrcNumerics.hpp"

// ============================================================
// 共通: ターゲット検索 + メッセージ転送
// ============================================================

/*
 * PRIVMSG / NOTICE の共通処理。
 * isNotice=true のとき、エラー応答を送らない（NOTICE 仕様）。
 */
static void handleMessage(Server& server, Client* sender,
                          const Message& msg, bool isNotice)
{
    const std::string cmd = isNotice ? "NOTICE" : "PRIVMSG";

    // PRIVMSG のみエラーを返す
#define REPLY(code, text) do { if (!isNotice) server._sendNumeric(sender, code, text); } while(0)

    if (msg.getParam(0).empty())
    {
        REPLY(ERR_NORECIPIENT, ":No recipient given (" + cmd + ")");
        return;
    }
    const std::string& target = msg.getParam(0);
    const std::string& text   = msg.getParam(1);

    if (text.empty())
    {
        REPLY(ERR_NOTEXTTOSEND, ":No text to send");
        return;
    }

    // チャンネル宛て
    if (target[0] == '#' || target[0] == '&')
    {
        Channel* channel = server._findChannel(target);
        if (!channel)
        {
            REPLY(ERR_NOSUCHCHANNEL, target + " :No such channel");
            return;
        }
        if (!channel->isMember(sender))
        {
            REPLY(ERR_CANNOTSENDTOCHAN, target + " :Cannot send to channel");
            return;
        }
        // 送信者以外の全メンバーに転送
        server._broadcastToChannel(channel, sender,
            ":" + sender->getPrefix() + " " + cmd + " " + target + " :" + text, false);
        return;
    }

    // ユーザー宛て
    Client* dest = server._findClientByNick(target);
    if (!dest)
    {
        REPLY(ERR_NOSUCHNICK, target + " :No such nick/channel");
        return;
    }

    server._sendToClient(dest->getFd(),
        ":" + sender->getPrefix() + " " + cmd + " " + target + " :" + text);
#undef REPLY
}

// ============================================================
// PRIVMSG <target> :<text>
// ============================================================

void Server::_cmdPrivmsg(Client* client, const Message& msg)
{
    handleMessage(*this, client, msg, false);
}

// ============================================================
// NOTICE <target> :<text>
// ============================================================

void Server::_cmdNotice(Client* client, const Message& msg)
{
    handleMessage(*this, client, msg, true);
}
