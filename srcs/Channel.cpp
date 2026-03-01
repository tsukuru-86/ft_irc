#include "Channel.hpp"
#include "Client.hpp"

Channel::Channel(const std::string& name)
    : _name(name), _userLimit(0)
{
    _modes['i'] = false;  // invite-only
    _modes['t'] = false;  // topic-protected
    _modes['k'] = false;  // key
    _modes['l'] = false;  // user limit
}

Channel::~Channel() {}

// ── 基本情報 ──

const std::string& Channel::getName()  const { return _name; }
const std::string& Channel::getTopic() const { return _topic; }
void Channel::setTopic(const std::string& topic) { _topic = topic; }

// ── メンバー管理 ──

void Channel::addMember(Client* client)
{
    _members.insert(client);
    _invited.erase(client);  // 招待済みリストからは削除
}

void Channel::removeMember(Client* client)
{
    _members.erase(client);
    _operators.erase(client);
}

bool Channel::isMember(Client* client) const
{
    return _members.find(client) != _members.end();
}

size_t Channel::memberCount() const { return _members.size(); }

const std::set<Client*>& Channel::getMembers() const { return _members; }

// ── オペレーター管理 ──

void Channel::addOperator(Client* client)
{
    _operators.insert(client);
}

void Channel::removeOperator(Client* client)
{
    _operators.erase(client);
}

bool Channel::isOperator(Client* client) const
{
    return _operators.find(client) != _operators.end();
}

// ── チャンネルモード ──

bool Channel::isModeSet(char mode) const
{
    std::map<char, bool>::const_iterator it = _modes.find(mode);
    return it != _modes.end() && it->second;
}

void Channel::setMode(char mode, bool on)
{
    _modes[mode] = on;
}

const std::string& Channel::getKey() const { return _key; }
void Channel::setKey(const std::string& key) { _key = key; }

size_t Channel::getUserLimit() const { return _userLimit; }
void Channel::setUserLimit(size_t limit) { _userLimit = limit; }

// ── 招待管理 ──

void Channel::addInvited(Client* client)
{
    _invited.insert(client);
}

void Channel::removeInvited(Client* client)
{
    _invited.erase(client);
}

bool Channel::isInvited(Client* client) const
{
    return _invited.find(client) != _invited.end();
}

// ── ユーティリティ ──

/*
 * "+itkl" のようなモード文字列を返す
 */
std::string Channel::getModeString() const
{
    std::string result = "+";
    if (_modes.find('i') != _modes.end() && _modes.find('i')->second) result += 'i';
    if (_modes.find('t') != _modes.end() && _modes.find('t')->second) result += 't';
    if (_modes.find('k') != _modes.end() && _modes.find('k')->second) result += 'k';
    if (_modes.find('l') != _modes.end() && _modes.find('l')->second) result += 'l';
    if (result == "+") result = "";
    return result;
}

/*
 * NAMES リプライ用: "@op nick1 nick2 ..."
 * オペレーターには @ プレフィックスをつける
 */
std::string Channel::getNamesReply() const
{
    std::string result;
    for (std::set<Client*>::const_iterator it = _members.begin();
         it != _members.end(); ++it)
    {
        if (!result.empty()) result += ' ';
        if (isOperator(*it)) result += '@';
        result += (*it)->getNick();
    }
    return result;
}
