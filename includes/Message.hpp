#pragma once

#include <string>
#include <vector>

/*
 * IRC メッセージパーサー
 * フォーマット: [:prefix] COMMAND [param ...] [:trailing]\r\n
 *
 * 例: ":nick!user@host PRIVMSG #chan :hello world"
 *   prefix  = "nick!user@host"
 *   command = "PRIVMSG"
 *   params  = ["#chan", "hello world"]
 */
class Message {
public:
    explicit Message(const std::string& raw);

    const std::string&              getPrefix()  const;
    const std::string&              getCommand() const;
    const std::vector<std::string>& getParams()  const;

    // インデックスでパラメータを取得（範囲外は空文字列）
    std::string getParam(size_t idx) const;

private:
    std::string              _prefix;
    std::string              _command;
    std::vector<std::string> _params;

    void _parse(const std::string& raw);
};
