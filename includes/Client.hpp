#pragma once

#include <string>

class Client {
public:
    Client(int fd, const std::string& hostname);
    ~Client();

    // ── fd / ネットワーク ──
    int                 getFd()       const;
    const std::string&  getHostname() const;

    // ── 受信バッファ ──
    const std::string&  getRecvBuf()  const;
    void                appendRecvBuf(const std::string& data);
    void                clearRecvBuf();
    bool                extractLine(std::string& line);

    // ── 送信バッファ（部分送信対策） ──
    const std::string&  getSendBuf() const;
    void                appendSendBuf(const std::string& data);
    void                consumeSendBuf(size_t nbytes);
    void                clearSendBuf();
    bool                hasPendingSend() const;

    // ── 認証状態 ──
    bool isPassOk()     const;
    bool isRegistered() const;
    void setPassOk(bool ok);
    void setRegistered(bool reg);

    // ── ユーザー情報 ──
    const std::string& getNick()     const;
    const std::string& getUsername() const;
    const std::string& getRealname() const;
    void setNick(const std::string& nick);
    void setUsername(const std::string& username);
    void setRealname(const std::string& realname);

    // "nick!user@host" 形式のプレフィックス
    std::string getPrefix() const;

private:
    int         _fd;
    std::string _hostname;
    std::string _recvBuf;
    std::string _sendBuf;

    bool        _passOk;
    bool        _registered;
    std::string _nick;
    std::string _username;
    std::string _realname;
};
