#include "Client.hpp"

Client::Client(int fd, const std::string& hostname)
    : _fd(fd), _hostname(hostname), _passOk(false), _registered(false) {}

Client::~Client() {}

// ── fd / ネットワーク ──

int Client::getFd() const { return _fd; }
const std::string& Client::getHostname() const { return _hostname; }

// ── 受信バッファ ──

const std::string& Client::getRecvBuf() const { return _recvBuf; }
void Client::appendRecvBuf(const std::string& data) { _recvBuf += data; }
void Client::clearRecvBuf() { _recvBuf.clear(); }

/*
 * 受信バッファから \r\n または \n で終わる1行を取り出す。
 * 行が見つかれば line にセットして true を返す。
 * 見つからなければ false を返す（部分受信待ち）。
 */
bool Client::extractLine(std::string& line) {
    size_t pos = _recvBuf.find('\n');
    if (pos == std::string::npos)
        return false;

    line = _recvBuf.substr(0, pos);
    if (!line.empty() && line[line.size() - 1] == '\r')
        line.erase(line.size() - 1);

    _recvBuf.erase(0, pos + 1);
    return true;
}

// ── 送信バッファ ──

const std::string& Client::getSendBuf() const { return _sendBuf; }
void Client::appendSendBuf(const std::string& data) { _sendBuf += data; }
void Client::clearSendBuf() { _sendBuf.clear(); }
bool Client::hasPendingSend() const { return !_sendBuf.empty(); }

void Client::consumeSendBuf(size_t nbytes)
{
    if (nbytes >= _sendBuf.size())
    {
        _sendBuf.clear();
        return;
    }
    _sendBuf.erase(0, nbytes);
}

// ── 認証状態 ──

bool Client::isPassOk()     const { return _passOk; }
bool Client::isRegistered() const { return _registered; }
void Client::setPassOk(bool ok)      { _passOk     = ok; }
void Client::setRegistered(bool reg) { _registered = reg; }

// ── ユーザー情報 ──

const std::string& Client::getNick()     const { return _nick; }
const std::string& Client::getUsername() const { return _username; }
const std::string& Client::getRealname() const { return _realname; }
void Client::setNick(const std::string& nick)         { _nick     = nick; }
void Client::setUsername(const std::string& username) { _username = username; }
void Client::setRealname(const std::string& realname) { _realname = realname; }

// "nick!user@host" 形式のプレフィックスを返す
std::string Client::getPrefix() const {
    if (_nick.empty())     return _hostname;
    if (_username.empty()) return _nick + "@" + _hostname;
    return _nick + "!" + _username + "@" + _hostname;
}
