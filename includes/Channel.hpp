#pragma once

#include <string>
#include <set>
#include <map>

class Client;

class Channel {
public:
    explicit Channel(const std::string& name);
    ~Channel();

    // ── 基本情報 ──
    const std::string& getName()  const;
    const std::string& getTopic() const;
    void               setTopic(const std::string& topic);

    // ── メンバー管理 ──
    void addMember(Client* client);
    void removeMember(Client* client);
    bool isMember(Client* client) const;
    size_t memberCount() const;
    const std::set<Client*>& getMembers() const;

    // ── オペレーター管理 ──
    void addOperator(Client* client);
    void removeOperator(Client* client);
    bool isOperator(Client* client) const;

    // ── チャンネルモード (Phase 5 で本格使用) ──
    bool isModeSet(char mode) const;
    void setMode(char mode, bool on);
    const std::string& getKey() const;
    void setKey(const std::string& key);
    size_t getUserLimit() const;
    void setUserLimit(size_t limit);

    // ── 招待管理 (invite-only 用) ──
    void addInvited(Client* client);
    void removeInvited(Client* client);
    bool isInvited(Client* client) const;

    // ── ユーティリティ ──
    std::string getModeString() const;
    std::string getNamesReply() const;

private:
    std::string       _name;
    std::string       _topic;
    std::set<Client*> _members;
    std::set<Client*> _operators;
    std::set<Client*> _invited;

    // モードフラグ: i(invite-only), t(topic-protected), k(key), l(limit)
    std::map<char, bool> _modes;
    std::string          _key;
    size_t               _userLimit;
};
