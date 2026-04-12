#include "Server.hpp"
#include "IrcNumerics.hpp"
#include <iostream>
#include <sstream>
#include <cstdlib>

// ============================================================
// JOIN #channel [key]
// ============================================================

void Server::_cmdJoin(Client* client, const Message& msg)
{
    if (msg.getParam(0).empty())
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "JOIN :Not enough parameters");
        return;
    }

    std::string chanName = msg.getParam(0);
    std::string key      = msg.getParam(1);

    if (!_isValidChannelName(chanName))
    {
        _sendNumeric(client, ERR_NOSUCHCHANNEL, chanName + " :No such channel");
        return;
    }

    Channel* channel = _getOrCreateChannel(chanName);

    // 既に参加済み
    if (channel->isMember(client))
        return;

    // +i: invite-only
    if (channel->isModeSet('i') && !channel->isInvited(client))
    {
        _sendNumeric(client, ERR_INVITEONLYCHAN, chanName + " :Cannot join channel (+i)");
        return;
    }

    // +l: user limit
    if (channel->isModeSet('l') && channel->memberCount() >= channel->getUserLimit())
    {
        _sendNumeric(client, ERR_CHANNELISFULL, chanName + " :Cannot join channel (+l)");
        return;
    }

    // +k: key
    if (channel->isModeSet('k') && channel->getKey() != key)
    {
        _sendNumeric(client, ERR_BADCHANNELKEY, chanName + " :Cannot join channel (+k)");
        return;
    }

    // メンバー追加
    channel->addMember(client);

    // 最初のメンバーはオペレーターになる
    if (channel->memberCount() == 1)
        channel->addOperator(client);

    // 全メンバーに JOIN 通知
    _broadcastToChannel(channel, client,
        ":" + client->getPrefix() + " JOIN " + chanName, true);

    // TOPIC 送信（設定されていれば）
    if (!channel->getTopic().empty())
        _sendNumeric(client, RPL_TOPIC, chanName + " :" + channel->getTopic());
    else
        _sendNumeric(client, RPL_NOTOPIC, chanName + " :No topic is set");

    // NAMES リスト送信
    _sendNumeric(client, RPL_NAMREPLY, "= " + chanName + " :" + channel->getNamesReply());
    _sendNumeric(client, RPL_ENDOFNAMES, chanName + " :End of /NAMES list");

    std::cout << "[channel] " << client->getNick() << " joined " << chanName << std::endl;
}

// ============================================================
// PART #channel [reason]
// ============================================================

void Server::_cmdPart(Client* client, const Message& msg)
{
    if (msg.getParam(0).empty())
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "PART :Not enough parameters");
        return;
    }

    std::string chanName = msg.getParam(0);
    std::string reason   = msg.getParam(1);

    Channel* channel = _findChannel(chanName);
    if (!channel)
    {
        _sendNumeric(client, ERR_NOSUCHCHANNEL, chanName + " :No such channel");
        return;
    }

    if (!channel->isMember(client))
    {
        _sendNumeric(client, ERR_NOTONCHANNEL, chanName + " :You're not on that channel");
        return;
    }

    // PART メッセージを全員に通知
    std::string partMsg = ":" + client->getPrefix() + " PART " + chanName;
    if (!reason.empty())
        partMsg += " :" + reason;
    _broadcastToChannel(channel, client, partMsg, true);

    channel->removeMember(client);

    if (channel->memberCount() > 0)
    {
        // オペレーター不在なら先頭メンバーを昇格
        bool hasOperator = false;
        const std::set<Client*>& members = channel->getMembers();
        for (std::set<Client*>::const_iterator it = members.begin();
             it != members.end(); ++it)
        {
            if (channel->isOperator(*it))
            {
                hasOperator = true;
                break;
            }
        }
        if (!hasOperator)
            channel->addOperator(*members.begin());
    }

    // チャンネルが空になったら削除
    if (channel->memberCount() == 0)
    {
        std::cout << "[channel] deleted: " << chanName << std::endl;
        _channels.erase(chanName);
        delete channel;
    }

    std::cout << "[channel] " << client->getNick() << " left " << chanName << std::endl;
}

// ============================================================
// TOPIC #channel [new_topic]
// ============================================================

void Server::_cmdTopic(Client* client, const Message& msg)
{
    if (msg.getParam(0).empty())
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "TOPIC :Not enough parameters");
        return;
    }

    std::string chanName = msg.getParam(0);
    Channel* channel = _findChannel(chanName);

    if (!channel)
    {
        _sendNumeric(client, ERR_NOSUCHCHANNEL, chanName + " :No such channel");
        return;
    }

    if (!channel->isMember(client))
    {
        _sendNumeric(client, ERR_NOTONCHANNEL, chanName + " :You're not on that channel");
        return;
    }

    // パラメータが1つだけ → トピック確認
    if (msg.getParams().size() == 1)
    {
        if (channel->getTopic().empty())
            _sendNumeric(client, RPL_NOTOPIC, chanName + " :No topic is set");
        else
            _sendNumeric(client, RPL_TOPIC, chanName + " :" + channel->getTopic());
        return;
    }

    // パラメータ2つ → トピック設定
    // +t モード時はオペレーターのみ変更可
    if (channel->isModeSet('t') && !channel->isOperator(client))
    {
        _sendNumeric(client, ERR_CHANOPRIVSNEEDED, chanName + " :You're not channel operator");
        return;
    }

    std::string newTopic = msg.getParam(1);
    channel->setTopic(newTopic);

    // 全メンバーに通知
    _broadcastToChannel(channel, client,
        ":" + client->getPrefix() + " TOPIC " + chanName + " :" + newTopic, true);

    std::cout << "[channel] " << chanName << " topic set by " << client->getNick()
              << ": " << newTopic << std::endl;
}

// ============================================================
// KICK #channel <nick> [reason]
// ============================================================

void Server::_cmdKick(Client* client, const Message& msg)
{
    if (msg.getParams().size() < 2)
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "KICK :Not enough parameters");
        return;
    }

    const std::string chanName = msg.getParam(0);
    const std::string targetNick = msg.getParam(1);
    std::string reason = msg.getParam(2);
    if (reason.empty())
        reason = client->getNick();

    Channel* channel = _findChannel(chanName);
    if (!channel)
    {
        _sendNumeric(client, ERR_NOSUCHCHANNEL, chanName + " :No such channel");
        return;
    }
    if (!channel->isMember(client))
    {
        _sendNumeric(client, ERR_NOTONCHANNEL, chanName + " :You're not on that channel");
        return;
    }
    if (!channel->isOperator(client))
    {
        _sendNumeric(client, ERR_CHANOPRIVSNEEDED, chanName + " :You're not channel operator");
        return;
    }

    Client* target = _findClientByNick(targetNick);
    if (!target)
    {
        _sendNumeric(client, ERR_NOSUCHNICK, targetNick + " :No such nick/channel");
        return;
    }
    if (!channel->isMember(target))
    {
        _sendNumeric(client, ERR_USERNOTINCHANNEL,
                     targetNick + " " + chanName + " :They aren't on that channel");
        return;
    }

    _broadcastToChannel(channel, client,
        ":" + client->getPrefix() + " KICK " + chanName + " " + targetNick + " :" + reason,
        true);
    channel->removeMember(target);

    if (channel->memberCount() == 0)
    {
        _channels.erase(chanName);
        delete channel;
        return;
    }

    bool hasOperator = false;
    const std::set<Client*>& members = channel->getMembers();
    for (std::set<Client*>::const_iterator it = members.begin(); it != members.end(); ++it)
    {
        if (channel->isOperator(*it))
        {
            hasOperator = true;
            break;
        }
    }
    if (!hasOperator)
        channel->addOperator(*members.begin());
}

// ============================================================
// INVITE <nick> #channel
// ============================================================

void Server::_cmdInvite(Client* client, const Message& msg)
{
    if (msg.getParams().size() < 2)
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "INVITE :Not enough parameters");
        return;
    }

    const std::string targetNick = msg.getParam(0);
    const std::string chanName = msg.getParam(1);

    Channel* channel = _findChannel(chanName);
    if (!channel)
    {
        _sendNumeric(client, ERR_NOSUCHCHANNEL, chanName + " :No such channel");
        return;
    }
    if (!channel->isMember(client))
    {
        _sendNumeric(client, ERR_NOTONCHANNEL, chanName + " :You're not on that channel");
        return;
    }
    // +i モード時はオペレーターのみ招待可能
    if (channel->isModeSet('i') && !channel->isOperator(client))
    {
        _sendNumeric(client, ERR_CHANOPRIVSNEEDED, chanName + " :You're not channel operator");
        return;
    }

    Client* target = _findClientByNick(targetNick);
    if (!target)
    {
        _sendNumeric(client, ERR_NOSUCHNICK, targetNick + " :No such nick/channel");
        return;
    }
    if (channel->isMember(target))
    {
        _sendNumeric(client, ERR_USERONCHANNEL,
                     targetNick + " " + chanName + " :is already on channel");
        return;
    }

    channel->addInvited(target);
    _sendNumeric(client, RPL_INVITING, targetNick + " " + chanName);
    _sendToClient(target->getFd(),
                  ":" + client->getPrefix() + " INVITE " + targetNick + " :" + chanName);
}

// ============================================================
// MODE #channel [modestring [params...]]
// 対応: i, t, k, o, l
// ============================================================

void Server::_cmdMode(Client* client, const Message& msg)
{
    if (msg.getParam(0).empty())
    {
        _sendNumeric(client, ERR_NEEDMOREPARAMS, "MODE :Not enough parameters");
        return;
    }

    const std::string chanName = msg.getParam(0);
    Channel* channel = _findChannel(chanName);
    if (!channel)
    {
        _sendNumeric(client, ERR_NOSUCHCHANNEL, chanName + " :No such channel");
        return;
    }

    // MODE #channel -> 現在のモードを返す
    if (msg.getParams().size() == 1)
    {
        std::string modes = channel->getModeString();
        std::string extra;
        if (channel->isModeSet('k')) extra += " " + channel->getKey();
        if (channel->isModeSet('l'))
        {
            std::ostringstream oss;
            oss << channel->getUserLimit();
            extra += " " + oss.str();
        }
        _sendNumeric(client, RPL_CHANNELMODEIS, chanName + " " + modes + extra);
        return;
    }

    if (!channel->isMember(client))
    {
        _sendNumeric(client, ERR_NOTONCHANNEL, chanName + " :You're not on that channel");
        return;
    }
    if (!channel->isOperator(client))
    {
        _sendNumeric(client, ERR_CHANOPRIVSNEEDED, chanName + " :You're not channel operator");
        return;
    }

    const std::string modeStr = msg.getParam(1);
    bool adding = true;
    size_t argIdx = 2;

    std::string addModes;
    std::string removeModes;
    std::vector<std::string> modeParams;

    for (size_t i = 0; i < modeStr.size(); ++i)
    {
        char m = modeStr[i];
        if (m == '+')
        {
            adding = true;
            continue;
        }
        if (m == '-')
        {
            adding = false;
            continue;
        }

        if (m == 'i' || m == 't')
        {
            channel->setMode(m, adding);
            if (adding) addModes += m;
            else        removeModes += m;
        }
        else if (m == 'k')
        {
            if (adding)
            {
                if (argIdx >= msg.getParams().size()) continue;
                if (channel->isModeSet('k'))
                {
                    _sendNumeric(client, ERR_KEYSET, chanName + " :Channel key already set");
                    continue;
                }
                const std::string key = msg.getParam(argIdx++);
                channel->setMode('k', true);
                channel->setKey(key);
                addModes += 'k';
                modeParams.push_back(key);
            }
            else
            {
                channel->setMode('k', false);
                channel->setKey("");
                removeModes += 'k';
            }
        }
        else if (m == 'l')
        {
            if (adding)
            {
                if (argIdx >= msg.getParams().size()) continue;
                const std::string limitStr = msg.getParam(argIdx++);
                long limit = std::strtol(limitStr.c_str(), NULL, 10);
                if (limit <= 0) continue;
                channel->setMode('l', true);
                channel->setUserLimit(static_cast<size_t>(limit));
                addModes += 'l';
                modeParams.push_back(limitStr);
            }
            else
            {
                channel->setMode('l', false);
                channel->setUserLimit(0);
                removeModes += 'l';
            }
        }
        else if (m == 'o')
        {
            if (argIdx >= msg.getParams().size()) continue;
            const std::string targetNick = msg.getParam(argIdx++);
            Client* target = _findClientByNick(targetNick);
            if (!target || !channel->isMember(target))
            {
                _sendNumeric(client, ERR_USERNOTINCHANNEL,
                             targetNick + " " + chanName + " :They aren't on that channel");
                continue;
            }

            if (adding) channel->addOperator(target);
            else        channel->removeOperator(target);

            if (adding) addModes += 'o';
            else        removeModes += 'o';
            modeParams.push_back(targetNick);
        }
        else
        {
            _sendNumeric(client, ERR_UNKNOWNMODE,
                         std::string(1, m) + " :is unknown mode char to me");
        }
    }

    std::string modeOut;
    if (!addModes.empty())    modeOut += "+" + addModes;
    if (!removeModes.empty()) modeOut += "-" + removeModes;
    if (modeOut.empty())
        return;

    std::string msgOut = ":" + client->getPrefix() + " MODE " + chanName + " " + modeOut;
    for (size_t i = 0; i < modeParams.size(); ++i)
        msgOut += " " + modeParams[i];

    _broadcastToChannel(channel, client, msgOut, true);
}
