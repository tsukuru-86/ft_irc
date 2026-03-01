#include "Message.hpp"
#include <cctype>

Message::Message(const std::string& raw) {
    _parse(raw);
}

const std::string& Message::getPrefix()  const { return _prefix; }
const std::string& Message::getCommand() const { return _command; }
const std::vector<std::string>& Message::getParams() const { return _params; }

std::string Message::getParam(size_t idx) const {
    if (idx < _params.size())
        return _params[idx];
    return "";
}

/*
 * IRC メッセージを解析する。
 *
 * 1. ':' で始まる場合はプレフィックスを切り出す
 * 2. 次のトークンをコマンドとして読む（大文字に正規化）
 * 3. 残りをスペース区切りでパラメータとして読む
 *    ':' で始まるトークンは trailing（残り全体が1つのパラメータ）
 */
void Message::_parse(const std::string& raw) {
    std::string s = raw;

    // 1. プレフィックス
    if (!s.empty() && s[0] == ':') {
        size_t pos = s.find(' ');
        if (pos == std::string::npos) {
            _prefix = s.substr(1);
            return;
        }
        _prefix = s.substr(1, pos - 1);
        s = s.substr(pos + 1);
    }

    // 先頭の空白を読み飛ばす
    size_t start = s.find_first_not_of(' ');
    if (start == std::string::npos) return;
    s = s.substr(start);

    // 2. コマンド
    size_t pos = s.find(' ');
    if (pos == std::string::npos) {
        _command = s;
    } else {
        _command = s.substr(0, pos);
        s = s.substr(pos + 1);
    }
    // 大文字正規化
    for (size_t i = 0; i < _command.size(); ++i)
        _command[i] = static_cast<char>(
            std::toupper(static_cast<unsigned char>(_command[i])));

    if (pos == std::string::npos) return;

    // 3. パラメータ
    while (!s.empty()) {
        start = s.find_first_not_of(' ');
        if (start == std::string::npos) break;
        s = s.substr(start);

        // trailing パラメータ（':' で始まる → 残り全部）
        if (s[0] == ':') {
            _params.push_back(s.substr(1));
            break;
        }

        pos = s.find(' ');
        if (pos == std::string::npos) {
            _params.push_back(s);
            break;
        }
        _params.push_back(s.substr(0, pos));
        s = s.substr(pos + 1);
    }
}
